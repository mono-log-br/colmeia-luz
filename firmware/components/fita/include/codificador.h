#pragma once

#include <stdint.h>

#include "driver/rmt_encoder.h"

/* Codificador RMT do WS2812: bytes em bits (0,3 µs / 0,9 µs) e o reset no fim. Como o exemplo led_strip do IDF. */
esp_err_t codificador_fita_novo(uint32_t resolucao_hz, rmt_encoder_handle_t *codificador);
