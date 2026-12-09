/*
 * A demo da bancada (toque curto no BOOT): um nicho aceso corre na diagonal pela grade, quica nas bordas e troca de
 * cor a cada batida, como o logo que quica na tela parada. Quando acerta um canto em cheio, a colmeia inteira acende
 * por um passo. Tudo sai do tempo desde que a demo ligou: sem estado, dá para testar qualquer passo.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "luz_mapa.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LUZ_DEMO_PASSO_MS 350
#define LUZ_DEMO_CORES 6

/* Linha e coluna (0 = A, 0 = coluna 1) de um código letra+número ("B12"); false se o código não é assim. */
bool luz_demo_posicao_do_codigo(const char *codigo, int *linha, int *coluna);

/* Onde está, no passo n, quem anda e volta entre 0 e tamanho-1 (começa em "inicio", indo para cima). */
int luz_demo_quique(int64_t passo, int inicio, int tamanho);

/* Quantas vezes já bateu numa ponta até o passo n (contando o próprio passo). */
int luz_demo_batidas(int64_t passo, int inicio, int tamanho);

/* Monta o quadro da demo para o mapa, decorrido_ms depois de ligar: o nicho da vez (moldura, todos os lados que
 * ele tem) ou, no passo em que acerta um canto, todos. Devolve quantos acesos. */
int luz_demo_quadro(const luz_mapa_t *mapa, int64_t decorrido_ms, luz_quadro_t *quadro);

#ifdef __cplusplus
}
#endif
