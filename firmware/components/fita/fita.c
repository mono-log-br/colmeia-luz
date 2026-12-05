#include "fita.h"

#include <stdlib.h>
#include <string.h>

#include "codificador.h"
#include "driver/rmt_tx.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "sdkconfig.h"

static const char *TAG = "fita";

#define RESOLUCAO_HZ (10 * 1000 * 1000) /* 0,1 µs por tique */
#ifdef CONFIG_COLMEIA_FITA_RGBW
#define BYTES_POR_LED 4
#else
#define BYTES_POR_LED 3
#endif

static const int gpios[FITA_SAIDAS] = { CONFIG_COLMEIA_GPIO_SAIDA0, CONFIG_COLMEIA_GPIO_SAIDA1 };
static rmt_channel_handle_t canais[FITA_SAIDAS];
static rmt_encoder_handle_t codificadores[FITA_SAIDAS];
static uint8_t *envio[FITA_SAIDAS]; /* na ordem da fita: G, R, B (, W) */

esp_err_t fita_iniciar(void)
{
    for (int s = 0; s < FITA_SAIDAS; s++) {
        if (gpios[s] < 0) {
            continue;
        }
        rmt_tx_channel_config_t config = {
            .clk_src = RMT_CLK_SRC_DEFAULT,
            .gpio_num = gpios[s],
            /* O C6 tem 48 símbolos por canal e não tem DMA no RMT: cada canal fica com o seu bloco. */
            .mem_block_symbols = 48,
            .resolution_hz = RESOLUCAO_HZ,
            .trans_queue_depth = 2,
        };
        ESP_RETURN_ON_ERROR(rmt_new_tx_channel(&config, &canais[s]), TAG, "canal RMT da saída %d", s);
        ESP_RETURN_ON_ERROR(codificador_fita_novo(RESOLUCAO_HZ, &codificadores[s]), TAG, "codificador");
        ESP_RETURN_ON_ERROR(rmt_enable(canais[s]), TAG, "rmt_enable");
        envio[s] = heap_caps_calloc(CONFIG_COLMEIA_LEDS_MAX_SAIDA, BYTES_POR_LED, MALLOC_CAP_INTERNAL);
        ESP_RETURN_ON_FALSE(envio[s], ESP_ERR_NO_MEM, TAG, "sem memória");
        ESP_LOGI(TAG, "saída %d no GPIO %d, até %d LEDs", s, gpios[s], CONFIG_COLMEIA_LEDS_MAX_SAIDA);
    }
    return ESP_OK;
}

esp_err_t fita_enviar(const uint8_t *const rgb[FITA_SAIDAS], const uint16_t leds[FITA_SAIDAS])
{
    rmt_transmit_config_t config = { .loop_count = 0 };
    bool enviou[FITA_SAIDAS] = { false };
    for (int s = 0; s < FITA_SAIDAS; s++) {
        if (canais[s] == NULL || rgb[s] == NULL || leds[s] == 0) {
            continue;
        }
        uint16_t n = leds[s] > CONFIG_COLMEIA_LEDS_MAX_SAIDA ? CONFIG_COLMEIA_LEDS_MAX_SAIDA : leds[s];
        uint8_t *d = envio[s];
        for (uint16_t i = 0; i < n; i++) {
            const uint8_t *p = &rgb[s][3 * i];
            *d++ = p[1];
            *d++ = p[0];
            *d++ = p[2];
#ifdef CONFIG_COLMEIA_FITA_RGBW
            *d++ = 0;
#endif
        }
        esp_err_t err = rmt_transmit(canais[s], codificadores[s], envio[s], (size_t)n * BYTES_POR_LED, &config);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "rmt_transmit %d: %s", s, esp_err_to_name(err));
            continue;
        }
        enviou[s] = true;
    }
    for (int s = 0; s < FITA_SAIDAS; s++) {
        if (enviou[s]) {
            rmt_tx_wait_all_done(canais[s], 100);
        }
    }
    return ESP_OK;
}
