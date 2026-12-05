/*
 * As fitas de LED (WS2812B/SK6812) nas duas saídas, pelo RMT do ESP32-C6 (um canal de transmissão por saída).
 */
#pragma once

#include <stdint.h>

#include "esp_err.h"

#define FITA_SAIDAS 2

esp_err_t fita_iniciar(void);

/* Manda as duas saídas ao mesmo tempo e espera terminar. rgb[i] tem 3*leds[i] bytes (R, G, B); NULL ou 0 LEDs
 * pula a saída. */
esp_err_t fita_enviar(const uint8_t *const rgb[FITA_SAIDAS], const uint16_t leds[FITA_SAIDAS]);
