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

static void IRAM_ATTR enviar(uint32_t rgb)
{
    const uint32_t por_us = esp_rom_get_cpu_ticks_per_us();
    const uint32_t t0h = por_us * 35 / 100, t1h = por_us * 70 / 100, periodo = por_us * 125 / 100;
    /* Do GPIO 32 em diante (o LED do ESP32-S3-LCD-1.47B é o 38) o pino fica no segundo registrador. */
#if CONFIG_COLMEIA_GPIO_LED_PLACA >= 32
    const uint32_t pino = 1u << (CONFIG_COLMEIA_GPIO_LED_PLACA - 32);
    const uint32_t reg_alto = GPIO_OUT1_W1TS_REG, reg_baixo = GPIO_OUT1_W1TC_REG;
#else
    const uint32_t pino = 1u << CONFIG_COLMEIA_GPIO_LED_PLACA;
    const uint32_t reg_alto = GPIO_OUT_W1TS_REG, reg_baixo = GPIO_OUT_W1TC_REG;
#endif
    portENTER_CRITICAL(&trava);
    /* A primeira volta do laço sai lenta (medido na placa: 264 ciclos de nível alto em vez de 64, 1,65 µs em vez de
     * 0,4), e o LED lia o primeiro bit como 1: "apagado" virava vermelho a meia força. Por isso a volta 24 é de
     * aquecimento: faz tudo igual, mas sem mexer no pino (máscara 0). */
    for (int i = 24; i >= 0; i--) {
        uint32_t bit = i == 24 ? 0 : pino;
        uint32_t alto = i < 24 && ((rgb >> i) & 1) ? t1h : t0h;
        uint32_t inicio = esp_cpu_get_cycle_count();
        REG_WRITE(reg_alto, bit);
        while (esp_cpu_get_cycle_count() - inicio < alto) {
        }
        REG_WRITE(reg_baixo, bit);
        while (esp_cpu_get_cycle_count() - inicio < periodo) {
        }
    }
    portEXIT_CRITICAL(&trava);
}

void led_placa_cor(uint8_t r, uint8_t g, uint8_t b)
{
    /* Nesta placa o primeiro byte é o vermelho (RGB, não o GRB do WS2812 comum): o primeiro bit lido como 1 acendia
     * o vermelho. */
    uint32_t rgb = ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
    if (rgb == ultima) {
        return;
    }
    if (!iniciado) {
        gpio_config_t config = { .pin_bit_mask = 1ULL << CONFIG_COLMEIA_GPIO_LED_PLACA, .mode = GPIO_MODE_OUTPUT };
        gpio_config(&config);
        gpio_set_level(CONFIG_COLMEIA_GPIO_LED_PLACA, 0);
        /* Reset folgado antes do primeiro quadro: o pino pode ter ficado em nível alto desde que a placa ligou. */
        esp_rom_delay_us(1000);
        iniciado = true;
    }
    enviar(rgb);
    esp_rom_delay_us(300); /* reset */
    ultima = rgb;
}

#else

void led_placa_cor(uint8_t r, uint8_t g, uint8_t b)
{
}

#endif
