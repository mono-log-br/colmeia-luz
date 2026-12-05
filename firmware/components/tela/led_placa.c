/*
 * O LED RGB da placa: um WS2812 só, escrito bit a bit com as interrupções desligadas (~30 µs). Os dois canais
 * de transmissão do RMT do C6 são das fitas. Só é escrito quando a cor muda.
 */
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_cpu.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "sdkconfig.h"
#include "soc/gpio_reg.h"
#include "soc/soc.h"
#include "tela.h"

#if CONFIG_COLMEIA_GPIO_LED_PLACA >= 0

static portMUX_TYPE trava = portMUX_INITIALIZER_UNLOCKED;
static bool iniciado;
static uint32_t ultima = 0xFFFFFFFF;

static void IRAM_ATTR enviar(uint32_t grb)
{
    const uint32_t por_us = esp_rom_get_cpu_ticks_per_us();
    const uint32_t t0h = por_us * 35 / 100, t1h = por_us * 70 / 100, periodo = por_us * 125 / 100;
    const uint32_t bit = 1u << CONFIG_COLMEIA_GPIO_LED_PLACA;
    portENTER_CRITICAL(&trava);
    for (int i = 23; i >= 0; i--) {
        uint32_t alto = (grb >> i) & 1 ? t1h : t0h;
        uint32_t inicio = esp_cpu_get_cycle_count();
        REG_WRITE(GPIO_OUT_W1TS_REG, bit);
        while (esp_cpu_get_cycle_count() - inicio < alto) {
        }
        REG_WRITE(GPIO_OUT_W1TC_REG, bit);
        while (esp_cpu_get_cycle_count() - inicio < periodo) {
        }
    }
    portEXIT_CRITICAL(&trava);
}

void led_placa_cor(uint8_t r, uint8_t g, uint8_t b)
{
    uint32_t grb = ((uint32_t)g << 16) | ((uint32_t)r << 8) | b;
    if (grb == ultima) {
        return;
    }
    if (!iniciado) {
        gpio_config_t config = { .pin_bit_mask = 1ULL << CONFIG_COLMEIA_GPIO_LED_PLACA, .mode = GPIO_MODE_OUTPUT };
        gpio_config(&config);
        gpio_set_level(CONFIG_COLMEIA_GPIO_LED_PLACA, 0);
        esp_rom_delay_us(300);
        iniciado = true;
    }
    enviar(grb);
    esp_rom_delay_us(300); /* reset */
    ultima = grb;
}

#else

void led_placa_cor(uint8_t r, uint8_t g, uint8_t b)
{
}

#endif
