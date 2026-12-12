#include "tela.h"

#include <stdbool.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "fonte.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "luz_painel.h"
#include "luz_pareamento.h"
#include "qrcode.h"
#include "sdkconfig.h"

static const char *TAG = "tela";

#ifdef CONFIG_COLMEIA_TELA

#define LARGURA CONFIG_COLMEIA_TELA_LARGURA
#define ALTURA CONFIG_COLMEIA_TELA_ALTURA
#define ESPACO 2 /* entre as linhas */
#define FAIXA_MAX (FONTE_GRANDE_ALTURA + ESPACO) /* uma linha de texto grande e o espaço depois dela */
#define MARGEM 8

/* O símbolo da mono.log (design/marca/simbolo.svg) no canto de cima, à direita, com quase metade da altura da tela: a
 * caixa escura de cantos redondos com a grade 5 x 5 de casas, as acesas formando o M e as outras em amarelo a 14%
 * sobre a caixa. Desenhado das medidas do SVG (em milésimos da unidade do viewBox de 40), pixel a pixel, sem imagem
 * guardada. */
#define LOGO 82
#define LOGO_X (LARGURA - MARGEM - LOGO)
#define LOGO_CAIXA 0x10C4  /* #141a22 */
#define LOGO_ACESA 0xFEA1  /* #ffd60a */
#define LOGO_APAGADA 0x31A3 /* #ffd60a a 14% sobre a caixa */
static const uint8_t logo_m[5] = { 0x11, 0x1B, 0x15, 0x11, 0x11 }; /* bit 4 = coluna da esquerda */

/* A página do QR, no fundo branco, com a mesma borda dos quatro lados (QR_BORDA): o QR à esquerda, na altura toda;
 * à direita, o símbolo no alto, rente ao topo do QR, e o texto rente ao pé dele. A borda fica menor que os 4 módulos
 * do padrão em troca do módulo maior, que pesa mais na leitura de perto. */
#define QR_MODULOS 21
#define QR_PASSO ((ALTURA - 24) / QR_MODULOS)
#define QR_LADO (QR_MODULOS * QR_PASSO)
#define QR_BORDA ((ALTURA - QR_LADO) / 2)
#define QR_TEXTO_X (2 * QR_BORDA + QR_LADO)
#define TEXTO_PE 5 /* as linhas vazias embaixo da letra */
static uint32_t qr_linhas[QR_MODULOS]; /* bit x = módulo escuro */
static char qr_texto[32];
static bool qr_pronto; /* qr_linhas é o de qr_texto */
static bool com_qr;    /* o desenho de agora */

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

    /* A luz de fundo por PWM (LEDC; o RMT é das fitas), apagada até a primeira imagem. */
    ledc_timer_config_t relogio = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ledc_channel_config_t canal = {
        .gpio_num = CONFIG_COLMEIA_TELA_BL,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
    };
    if (ledc_timer_config(&relogio) != ESP_OK || ledc_channel_config(&canal) != ESP_OK) {
        return ESP_FAIL;
    }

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
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 1023 * CONFIG_COLMEIA_TELA_BRILHO / 100);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
    ESP_LOGI(TAG, "tela %dx%d", LARGURA, ALTURA);
    return ESP_OK;
}

/* O byte que pinta o fundo: com o QR, branco (a margem dele vira a tela toda) e o texto preto. */
static int fundo(void)
{
    return com_qr ? 0xFF : 0;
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

/* Dentro do retângulo de cantos redondos (x0, y0, lado, raio), tudo em milésimos? */
static bool dentro(int32_t u, int32_t v, int32_t x0, int32_t y0, int32_t lado, int32_t raio)
{
    int32_t x = u - x0, y = v - y0;
    if (x < 0 || y < 0 || x >= lado || y >= lado) {
        return false;
    }
    int32_t cx = x < raio ? raio - x : (x > lado - raio ? x - (lado - raio) : 0);
    int32_t cy = y < raio ? raio - y : (y > lado - raio ? y - (lado - raio) : 0);
    return cx * cx + cy * cy <= raio * raio;
}

/* A cor do símbolo no pixel (x, y) dele, ou 0 fora da caixa (o fundo). */
static uint16_t cor_do_logo(int x, int y)
{
    /* O centro do pixel em milésimos da unidade do SVG (a caixa tem 40). */
    int32_t u = (int32_t)(2 * x + 1) * 20000 / LOGO, v = (int32_t)(2 * y + 1) * 20000 / LOGO;
    if (!dentro(u, v, 0, 0, 40000, 9000)) {
        return 0;
    }
    /* Casas de 4 com passo de 5,5 a partir de 7, cantos de 0,8. */
    int col = (u - 7000) / 5500, lin = (v - 7000) / 5500;
    if (u >= 7000 && v >= 7000 && col < 5 && lin < 5 &&
        dentro(u, v, 7000 + col * 5500, 7000 + lin * 5500, 4000, 800)) {
        return (logo_m[lin] & (0x10 >> col)) ? LOGO_ACESA : LOGO_APAGADA;
    }
    return LOGO_CAIXA;
}

/* Pinta na faixa (que vai para as linhas y0 a y0 + altura da tela) a parte do símbolo que cai nelas. */
static void pintar_logo(int y0, int altura)
{
    int logo_x = com_qr ? LARGURA - QR_BORDA - LOGO : LOGO_X, logo_y = com_qr ? QR_BORDA : MARGEM;
    for (int fy = 0; fy < altura; fy++) {
        int y = y0 + fy - logo_y;
        if (y < 0 || y >= LOGO) {
            continue;
        }
        for (int x = 0; x < LOGO; x++) {
            uint16_t cor = cor_do_logo(x, y);
            faixa[fy * LARGURA + logo_x + x] = cor != 0 ? painel_cor(cor) : (com_qr ? 0xFFFF : 0);
        }
    }
}

static void pintar_qr(int y0, int altura)
{
    for (int fy = 0; fy < altura; fy++) {
        int y = y0 + fy - QR_BORDA;
        if (y < 0 || y >= QR_LADO) {
            continue;
        }
        int my = y / QR_PASSO;
        for (int x = 0; x < QR_LADO; x++) {
            int mx = x / QR_PASSO;
            bool escuro = (qr_linhas[my] >> mx & 1) != 0;
            faixa[fy * LARGURA + QR_BORDA + x] = escuro ? 0 : 0xFFFF;
        }
    }
}

/* O que fica ao lado do texto: o símbolo e, se houver, o QR. */
static void pintar_lados(int y0, int altura)
{
    pintar_logo(y0, altura);
    if (com_qr) {
        pintar_qr(y0, altura);
    }
}

static void guardar_qr(esp_qrcode_handle_t qr)
{
    if (esp_qrcode_get_size(qr) != QR_MODULOS) {
        return;
    }
    for (int y = 0; y < QR_MODULOS; y++) {
        qr_linhas[y] = 0;
        for (int x = 0; x < QR_MODULOS; x++) {
            qr_linhas[y] |= esp_qrcode_get_module(qr, x, y) ? 1u << x : 0;
        }
    }
    qr_pronto = true;
}

static void mostrar(const tela_linha_t *linhas, int n, int pe, const char *qr);

/* Uma linha da tela (o texto já quebrado: bytes de texto) e o espaço depois dela, com a parte do símbolo ao lado.
 * A normal usa a fonte 12x24 e a grande a 16x32, cada uma desenhada no seu tamanho. */
static int desenhar_linha(const char *texto, size_t bytes, bool grande, uint16_t cor, int y)
{
    int largura = grande ? FONTE_GRANDE_LARGURA : FONTE_LARGURA;
    int altura_letra = grande ? FONTE_GRANDE_ALTURA : FONTE_ALTURA;
    int altura = altura_letra + ESPACO;
    uint16_t frente = com_qr ? 0 : painel_cor(cor);
    memset(faixa, fundo(), LARGURA * altura * sizeof(uint16_t));
    const char *p = texto, *fim = texto + bytes;
    int x = MARGEM;
    if (com_qr) {
        /* Encostada à direita, embaixo do símbolo. */
        x = LARGURA - QR_BORDA;
        while (p < fim && luz_utf8_proximo(&p) != 0) {
            x -= largura;
        }
        p = texto;
    }
    while (p < fim) {
        uint32_t c = luz_utf8_proximo(&p);
        if (c == 0) {
            break;
        }
        const uint8_t *g = grande ? fonte_glifo_grande(c) : fonte_glifo(c);
        for (int gy = 0; gy < altura_letra; gy++) {
            uint16_t bits = (uint16_t)((g[2 * gy] << 8) | g[2 * gy + 1]);
            for (int gx = 0; gx < largura; gx++) {
                if (bits & (0x8000 >> gx)) {
                    faixa[gy * LARGURA + x + gx] = frente;
                }
            }
        }
        x += largura;
    }
    pintar_lados(y, altura);
    enviar_faixa(y, altura);
    return altura;
}

/* Quantas letras cabem numa linha que começa em y: ao lado do símbolo, até ele; abaixo dele, a largura toda. Com
 * o QR, o texto fica embaixo do símbolo, rente ao pé do QR. */
static int letras_na_linha(int y, bool grande)
{
    int inicio = com_qr ? QR_TEXTO_X : MARGEM;
    int fim = com_qr ? LARGURA - QR_BORDA : y < MARGEM + LOGO ? LOGO_X - MARGEM : LARGURA - MARGEM;
    return (fim - inicio) / (grande ? FONTE_GRANDE_LARGURA : FONTE_LARGURA);
}

/* Onde começam as linhas do pé da tela, para terminarem na margem de baixo (com o QR, rente ao pé dele). */
static int inicio_do_texto(const tela_linha_t *linhas, int n)
{
    int abaixo = 2 * MARGEM + LOGO, altura = -ESPACO;
    for (int i = 0; i < n; i++) {
        bool grande = linhas[i].escala == 2;
        const char *texto = linhas[i].texto != NULL ? linhas[i].texto : "";
        do {
            const char *resto;
            luz_painel_quebrar(texto, letras_na_linha(abaixo, grande), &resto);
            altura += (grande ? FONTE_GRANDE_ALTURA : FONTE_ALTURA) + ESPACO;
            texto = resto;
        } while (*texto != '\0');
    }
    int y = (com_qr ? QR_BORDA + QR_LADO : ALTURA - MARGEM) + TEXTO_PE - altura;
    return y > abaixo ? y : abaixo;
}

void tela_mostrar(const tela_linha_t *linhas, int n)
{
    mostrar(linhas, n, 0, NULL);
}

void tela_mostrar_pe(const tela_linha_t *linhas, int n, int pe)
{
    mostrar(linhas, n, pe, NULL);
}

void tela_mostrar_qr(const tela_linha_t *linhas, int n, const char *qr)
{
    mostrar(linhas, n, n, qr);
}

static void mostrar(const tela_linha_t *linhas, int n, int pe, const char *qr)
{
    if (painel == NULL) {
        return;
    }
    xSemaphoreTake(trava, portMAX_DELAY);
    if (qr != NULL && strcmp(qr, qr_texto) != 0) {
        strlcpy(qr_texto, qr, sizeof(qr_texto));
        qr_pronto = false;
        esp_qrcode_config_t config = {
            .display_func = guardar_qr,
            .max_qrcode_version = 1,
            .qrcode_ecc_level = ESP_QRCODE_ECC_MED,
        };
        if (esp_qrcode_generate(&config, qr) != ESP_OK || !qr_pronto) {
            ESP_LOGW(TAG, "o QR não coube");
        }
    }
    com_qr = qr != NULL && qr_pronto;
    memset(faixa, fundo(), LARGURA * MARGEM * sizeof(uint16_t));
    pintar_lados(0, MARGEM);
    enviar_faixa(0, MARGEM);
    int y = MARGEM;
    /* Linha comprida quebra nas palavras e continua embaixo; a que passa ao lado do símbolo é mais curta. */
    for (int i = 0; i < n && y < ALTURA; i++) {
        if (i == n - pe) {
            int inicio = inicio_do_texto(&linhas[i], pe);
            while (y < inicio) {
                int altura = inicio - y < FAIXA_MAX ? inicio - y : FAIXA_MAX;
                memset(faixa, fundo(), LARGURA * altura * sizeof(uint16_t));
                pintar_lados(y, altura);
                enviar_faixa(y, altura);
                y += altura;
            }
        }
        bool grande = linhas[i].escala == 2;
        const char *texto = linhas[i].texto != NULL ? linhas[i].texto : "";
        do {
            const char *resto;
            size_t bytes = luz_painel_quebrar(texto, letras_na_linha(y, grande), &resto);
            y += desenhar_linha(texto, bytes, grande, linhas[i].cor, y);
            texto = resto;
        } while (*texto != '\0' && y < ALTURA);
    }
    /* O resto: fundo e a parte de baixo do símbolo. */
    while (y < ALTURA) {
        memset(faixa, fundo(), LARGURA * FAIXA_MAX * sizeof(uint16_t));
        pintar_lados(y, FAIXA_MAX);
        enviar_faixa(y, FAIXA_MAX);
        y += FAIXA_MAX;
    }
    xSemaphoreGive(trava);
}

#else /* sem tela */

void tela_mostrar_pe(const tela_linha_t *linhas, int n, int pe)
{
}

esp_err_t tela_iniciar(void)
{
    ESP_LOGI(TAG, "sem tela");
    return ESP_OK;
}

void tela_mostrar(const tela_linha_t *linhas, int n)
{
}

void tela_mostrar_qr(const tela_linha_t *linhas, int n, const char *qr)
{
}

#endif
