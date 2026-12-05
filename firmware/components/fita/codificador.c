/*
 * Codificador RMT da fita: um codificador de bytes (cada bit vira um símbolo) seguido de um codificador de cópia
 * que manda o reset (nível baixo por 300 µs; os WS2812B mais novos pedem mais de 280 µs).
 */
#include "codificador.h"

#include <stdlib.h>

#include "esp_check.h"

static const char *TAG = "codificador";

typedef struct {
    rmt_encoder_t base;
    rmt_encoder_t *bytes;
    rmt_encoder_t *copia;
    int estado;
    rmt_symbol_word_t reset;
} codificador_fita_t;

static size_t codificar(rmt_encoder_t *encoder, rmt_channel_handle_t canal, const void *dados, size_t tamanho,
                        rmt_encode_state_t *estado_saida)
{
    codificador_fita_t *cod = __containerof(encoder, codificador_fita_t, base);
    rmt_encode_state_t sessao = RMT_ENCODING_RESET;
    rmt_encode_state_t estado = RMT_ENCODING_RESET;
    size_t simbolos = 0;
    switch (cod->estado) {
    case 0:
        simbolos += cod->bytes->encode(cod->bytes, canal, dados, tamanho, &sessao);
        if (sessao & RMT_ENCODING_COMPLETE) {
            cod->estado = 1;
        }
        if (sessao & RMT_ENCODING_MEM_FULL) {
            estado |= RMT_ENCODING_MEM_FULL;
            goto fim;
        }
        /* fall through */
    case 1:
        simbolos += cod->copia->encode(cod->copia, canal, &cod->reset, sizeof(cod->reset), &sessao);
        if (sessao & RMT_ENCODING_COMPLETE) {
            cod->estado = RMT_ENCODING_RESET;
            estado |= RMT_ENCODING_COMPLETE;
        }
        if (sessao & RMT_ENCODING_MEM_FULL) {
            estado |= RMT_ENCODING_MEM_FULL;
            goto fim;
        }
        break;
    default:
        break;
    }
fim:
    *estado_saida = estado;
    return simbolos;
}

static esp_err_t apagar(rmt_encoder_t *encoder)
{
    codificador_fita_t *cod = __containerof(encoder, codificador_fita_t, base);
    rmt_del_encoder(cod->bytes);
    rmt_del_encoder(cod->copia);
    free(cod);
    return ESP_OK;
}

static esp_err_t reiniciar(rmt_encoder_t *encoder)
{
    codificador_fita_t *cod = __containerof(encoder, codificador_fita_t, base);
    rmt_encoder_reset(cod->bytes);
    rmt_encoder_reset(cod->copia);
    cod->estado = RMT_ENCODING_RESET;
    return ESP_OK;
}

esp_err_t codificador_fita_novo(uint32_t resolucao_hz, rmt_encoder_handle_t *codificador)
{
    esp_err_t ret = ESP_OK;
    codificador_fita_t *cod = calloc(1, sizeof(codificador_fita_t));
    ESP_RETURN_ON_FALSE(cod, ESP_ERR_NO_MEM, TAG, "sem memória");
    cod->base.encode = codificar;
    cod->base.del = apagar;
    cod->base.reset = reiniciar;

    const uint32_t por_us = resolucao_hz / 1000000;
    rmt_bytes_encoder_config_t config_bytes = {
        .bit0 = { .level0 = 1, .duration0 = 3 * por_us / 10, .level1 = 0, .duration1 = 9 * por_us / 10 },
        .bit1 = { .level0 = 1, .duration0 = 9 * por_us / 10, .level1 = 0, .duration1 = 3 * por_us / 10 },
        .flags.msb_first = 1,
    };
    ESP_GOTO_ON_ERROR(rmt_new_bytes_encoder(&config_bytes, &cod->bytes), erro, TAG, "codificador de bytes");
    rmt_copy_encoder_config_t config_copia = {};
    ESP_GOTO_ON_ERROR(rmt_new_copy_encoder(&config_copia, &cod->copia), erro, TAG, "codificador de cópia");

    const uint32_t meio_reset = por_us * 300 / 2;
    cod->reset = (rmt_symbol_word_t) {
        .level0 = 0, .duration0 = meio_reset, .level1 = 0, .duration1 = meio_reset,
    };
    *codificador = &cod->base;
    return ESP_OK;
erro:
    if (cod->bytes) {
        rmt_del_encoder(cod->bytes);
    }
    if (cod->copia) {
        rmt_del_encoder(cod->copia);
    }
    free(cod);
    return ret;
}
