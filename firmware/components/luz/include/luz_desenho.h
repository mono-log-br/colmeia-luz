/*
 * O desenho: do mapa, do quadro e do relógio (ms) para os pixels de cada saída, com os ritmos, o teto de brilho
 * por canal, o teto de corrente total e os sinais do próprio aparelho na saída 0: nos 3 primeiros LEDs, e o de
 * conectando como 4 bolinhas âmbar em maré pela fita de cima (a do carregando da web do DSLOG); ao conectar, a fita
 * de cima inteira pisca verde.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "luz_mapa.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LUZ_LEDS_SINAL 3

/* A maré: 4 bolinhas de 1 LED, com 1 apagado entre elas, vão de uma ponta à outra da fita de cima e voltam em
 * 3,24 s. Na ida sai primeiro a da direita; na volta, a da esquerda: nunca se atravessam. Cada trecho arranca e
 * freia suave (cubic-bezier(.65, 0, .35, 1)). Fita de cima menor que LUZ_MARE_MIN_LEDS: o conectando fica nos 3
 * LEDs piscando. */
#define LUZ_MARE_BOLINHAS 4
#define LUZ_MARE_PASSO 2
#define LUZ_MARE_CICLO_MS 3240
#define LUZ_MARE_MIN_LEDS 12

typedef enum {
    LUZ_SINAL_APAGADO = 0,      /* conectado */
    LUZ_SINAL_CONFIGURACAO,     /* azul pulsando devagar */
    LUZ_SINAL_CONECTANDO,       /* maré âmbar na fita de cima; sem ela, âmbar 1 s aceso, 1 s apagado (também
                                   sem notícia) */
    LUZ_SINAL_ATUALIZANDO,      /* ciano fixo */
    LUZ_SINAL_CONECTOU,         /* a fita de cima inteira pisca verde (rápido), logo depois de conectar */
} luz_sinal_t;

typedef struct {
    uint8_t *rgb;               /* 3 bytes por LED, na ordem R, G, B (quem manda para a fita reordena) */
    uint16_t leds;              /* quantos LEDs desenhar (o buffer tem de ter 3*leds bytes) */
    uint16_t fita_cima;         /* só na saída 0: os LEDs da fita de cima (luz_fita_cima); 0 = não se sabe */
} luz_buffer_t;

/* O menor de cada teto entre o do mapa (pode ser NULL ou ter -1) e o do firmware. */
luz_limites_t luz_limites_efetivos(const luz_limites_t *mapa, const luz_limites_t *firmware);

bool luz_ritmo_aceso(luz_ritmo_t ritmo, int64_t agora_ms);

/* Os LEDs da fita de cima da saída 0 do mapa (do LED 0 ao último trecho de cima que não é o de baixo de outro
 * nicho), ou 0 se o mapa não diz. */
uint16_t luz_fita_cima(const luz_mapa_t *mapa);

/* Onde está a bolinha (0 = a da esquerda) da maré no instante, numa fita de leds LEDs, em milésimos de LED. */
int32_t luz_mare_posicao(int bolinha, int64_t agora_ms, uint16_t leds);

/* Desenha a maré nos leds LEDs de rgb (vale o maior de cada canal). A bolinha entre dois LEDs divide a cor entre
 * eles, na proporção da distância. */
void luz_mare_desenhar(int64_t agora_ms, const uint8_t cor[3], uint8_t *rgb, uint16_t leds);

/* A cor do sinal no instante, antes dos tetos. */
void luz_sinal_cor(luz_sinal_t sinal, int64_t agora_ms, uint8_t rgb[3]);

/*
 * Desenha um quadro. mapa e quadro podem ser NULL (nada de nicho). Os nichos acesos em quadro são desenhados
 * nos buffers pela ordem das saídas do mapa; onde dois trechos caem no mesmo LED (a fita do meio é de dois
 * nichos), vale o maior de cada canal. O sinal vai na saída 0 (nos 3 primeiros LEDs, ou a maré na fita de cima),
 * só se nenhum nicho estiver aceso neste instante. Devolve a corrente estimada (mA) depois dos tetos.
 */
uint32_t luz_desenhar(const luz_mapa_t *mapa, const luz_quadro_t *quadro, luz_sinal_t sinal, int64_t agora_ms,
                      const luz_limites_t *limites, luz_buffer_t *saidas, int n_saidas);

/* O teste das fitas (BOOT): todos os LEDs de todas as saídas na mesma cor pura, vermelho, verde e azul, uma por
 * LUZ_TESTE_COR_MS, em laço. Não usa mapa: serve para conferir ligação e fita antes do pareamento. */
#define LUZ_TESTE_COR_MS 1000

/* Desenha o teste, decorrido_ms depois de ligar, com os mesmos tetos de luz_desenhar. Devolve a corrente (mA). */
uint32_t luz_teste_desenhar(int64_t decorrido_ms, const luz_limites_t *limites, luz_buffer_t *saidas, int n_saidas);

#ifdef __cplusplus
}
#endif
