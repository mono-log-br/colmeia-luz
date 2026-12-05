/*
 * O desenho: do mapa, do quadro e do relógio (ms) para os pixels de cada saída, com os ritmos, o teto de brilho
 * por canal, o teto de corrente total e os sinais do próprio aparelho nos 3 primeiros LEDs da saída 0.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "luz_mapa.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LUZ_LEDS_SINAL 3

typedef enum {
    LUZ_SINAL_APAGADO = 0,      /* conectado */
    LUZ_SINAL_CONFIGURACAO,     /* azul pulsando devagar */
    LUZ_SINAL_CONECTANDO,       /* âmbar, 1 s aceso, 1 s apagado (também sem notícia) */
    LUZ_SINAL_ATUALIZANDO,      /* ciano fixo */
} luz_sinal_t;

typedef struct {
    uint8_t *rgb;               /* 3 bytes por LED, na ordem R, G, B (quem manda para a fita reordena) */
    uint16_t leds;              /* quantos LEDs desenhar (o buffer tem de ter 3*leds bytes) */
} luz_buffer_t;

/* O menor de cada teto entre o do mapa (pode ser NULL ou ter -1) e o do firmware. */
luz_limites_t luz_limites_efetivos(const luz_limites_t *mapa, const luz_limites_t *firmware);

bool luz_ritmo_aceso(luz_ritmo_t ritmo, int64_t agora_ms);

/* A cor do sinal no instante, antes dos tetos. */
void luz_sinal_cor(luz_sinal_t sinal, int64_t agora_ms, uint8_t rgb[3]);

/*
 * Desenha um quadro. mapa e quadro podem ser NULL (nada de nicho). Os nichos acesos em quadro são desenhados
 * nos buffers pela ordem das saídas do mapa; onde dois trechos caem no mesmo LED (a fita do meio é de dois
 * nichos), vale o maior de cada canal. O sinal vai nos 3 primeiros LEDs da saída 0, só se nenhum nicho estiver
 * aceso neste instante. Devolve a corrente estimada (mA) depois dos tetos.
 */
uint32_t luz_desenhar(const luz_mapa_t *mapa, const luz_quadro_t *quadro, luz_sinal_t sinal, int64_t agora_ms,
                      const luz_limites_t *limites, luz_buffer_t *saidas, int n_saidas);

#ifdef __cplusplus
}
#endif
