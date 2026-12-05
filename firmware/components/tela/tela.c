#include "tela.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "fonte.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "luz_pareamento.h"
#include "sdkconfig.h"

static const char *TAG = "tela";

#ifdef CONFIG_COLMEIA_TELA

#define LARGURA CONFIG_COLMEIA_TELA_LARGURA
#define ALTURA CONFIG_COLMEIA_TELA_ALTURA
#define FAIXA_MAX (FONTE_ALTURA * 2) /* uma linha de texto na escala 2 */
#define MARGEM 4

static esp_lcd_panel_handle_t painel;
static SemaphoreHandle_t trava;
static SemaphoreHandle_t envio_terminou;
static uint16_t *faixa; /* LARGURA x FAIXA_MAX pixels, na ordem de bytes do painel */

static bool ao_terminar_envio(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *dados, void *ctx)
{
    BaseType_t acordou = pdFALSE;
    xSemaphoreGiveFromISR(envio_terminou, &acordou);
    return acordou == pdTRUE;
}

static inline uint16_t painel_cor(uint16_t rgb565)
{
    return (uint16_t)((rgb565 >> 8) | (rgb565 << 8)); /* o SPI manda o byte alto primeiro */
}

esp_err_t tela_iniciar(void)
{
    trava = xSemaphoreCreateMutex();
    envio_terminou = xSemaphoreCreateBinary();
    faixa = heap_caps_malloc(LARGURA * FAIXA_MAX * sizeof(uint16_t), MALLOC_CAP_DMA);
    if (trava == NULL || envio_terminou == NULL || faixa == NULL) {
        return ESP_ERR_NO_MEM;
    }

    gpio_config_t bl = { .pin_bit_mask = 1ULL << CONFIG_COLMEIA_TELA_BL, .mode = GPIO_MODE_OUTPUT };
    gpio_config(&bl);
    gpio_set_level(CONFIG_COLMEIA_TELA_BL, 0);

    spi_bus_config_t barramento = {
        .sclk_io_num = CONFIG_COLMEIA_TELA_SCLK,
        .mosi_io_num = CONFIG_COLMEIA_TELA_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LARGURA * FAIXA_MAX * sizeof(uint16_t),
    };
    esp_err_t err = spi_bus_initialize(SPI2_HOST, &barramento, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "spi_bus_initialize: %s", esp_err_to_name(err));
        return err;
    }

    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_spi_config_t config_io = {
        .dc_gpio_num = CONFIG_COLMEIA_TELA_DC,
        .cs_gpio_num = CONFIG_COLMEIA_TELA_CS,
        .pclk_hz = CONFIG_COLMEIA_TELA_PCLK_HZ,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 4,
        .on_color_trans_done = ao_terminar_envio,
    };
    err = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &config_io, &io);
    if (err != ESP_OK) {
        return err;
    }
    esp_lcd_panel_dev_config_t config_painel = {
        .reset_gpio_num = CONFIG_COLMEIA_TELA_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    err = esp_lcd_new_panel_st7789(io, &config_painel, &painel);
    if (err != ESP_OK) {
        return err;
    }
    esp_lcd_panel_reset(painel);
    esp_lcd_panel_init(painel);
#ifdef CONFIG_COLMEIA_TELA_INVERTER
    esp_lcd_panel_invert_color(painel, true);
#endif
#ifdef CONFIG_COLMEIA_TELA_TROCA_XY
    esp_lcd_panel_swap_xy(painel, true);
#endif
    bool espelho_x = false, espelho_y = false;
#ifdef CONFIG_COLMEIA_TELA_ESPELHO_X
    espelho_x = true;
#endif
#ifdef CONFIG_COLMEIA_TELA_ESPELHO_Y
    espelho_y = true;
#endif
    esp_lcd_panel_mirror(painel, espelho_x, espelho_y);
    esp_lcd_panel_set_gap(painel, CONFIG_COLMEIA_TELA_GAP_X, CONFIG_COLMEIA_TELA_GAP_Y);
    esp_lcd_panel_disp_on_off(painel, true);

    tela_mostrar(NULL, 0);
    gpio_set_level(CONFIG_COLMEIA_TELA_BL, 1);
    ESP_LOGI(TAG, "tela %dx%d", LARGURA, ALTURA);
    return ESP_OK;
}

static void enviar_faixa(int y, int altura)
{
    if (altura <= 0) {
        return;
    }
    if (y + altura > ALTURA) {
        altura = ALTURA - y;
    }
    esp_lcd_panel_draw_bitmap(painel, 0, y, LARGURA, y + altura, faixa);
    xSemaphoreTake(envio_terminou, pdMS_TO_TICKS(200));
}

static int desenhar_linha(const tela_linha_t *linha, int y)
{
    int escala = linha->escala == 2 ? 2 : 1;
    int altura = FONTE_ALTURA * escala;
    uint16_t frente = painel_cor(linha->cor);
    memset(faixa, 0, LARGURA * altura * sizeof(uint16_t));
    int x = MARGEM;
    const char *p = linha->texto != NULL ? linha->texto : "";
    uint32_t c;
    while ((c = luz_utf8_proximo(&p)) != 0 && x + FONTE_LARGURA * escala <= LARGURA) {
        const uint8_t *glifo = fonte_glifo(c);
        for (int gy = 0; gy < FONTE_ALTURA; gy++) {
            for (int gx = 0; gx < FONTE_LARGURA; gx++) {
                if (!(glifo[gy] & (0x80 >> gx))) {
                    continue;
                }
                for (int sy = 0; sy < escala; sy++) {
                    for (int sx = 0; sx < escala; sx++) {
                        faixa[(gy * escala + sy) * LARGURA + x + gx * escala + sx] = frente;
                    }
                }
            }
        }
        x += FONTE_LARGURA * escala;
    }
    enviar_faixa(y, altura);
    return altura;
}

void tela_mostrar(const tela_linha_t *linhas, int n)
{
    if (painel == NULL) {
        return;
    }
    xSemaphoreTake(trava, portMAX_DELAY);
    int y = MARGEM;
    memset(faixa, 0, LARGURA * MARGEM * sizeof(uint16_t));
    enviar_faixa(0, MARGEM);
    for (int i = 0; i < n && y < ALTURA; i++) {
        y += desenhar_linha(&linhas[i], y);
        y += 2;
    }
    /* Limpa o resto. */
    memset(faixa, 0, LARGURA * FAIXA_MAX * sizeof(uint16_t));
    for (int linha = y - 2 > 0 ? y - 2 : 0; linha < ALTURA; linha += FAIXA_MAX) {
        enviar_faixa(linha, FAIXA_MAX);
    }
    xSemaphoreGive(trava);
}

#else /* sem tela */

esp_err_t tela_iniciar(void)
{
    ESP_LOGI(TAG, "sem tela");
    return ESP_OK;
}

void tela_mostrar(const tela_linha_t *linhas, int n)
{
}

#endif
