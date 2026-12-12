/*
 * O estado da luz e o laço de desenho (~50 Hz). Guarda o mapa e o quadro da conexão atual e o estado da conexão
 * (luz_conexao_t), tudo sob uma trava; a tarefa de desenho chama luz_desenhar e manda para as fitas, e o LED da
 * placa repete o sinal.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "luz_conexao.h"
#include "luz_mapa.h"

typedef void (*quadro_ao_mudar_t)(luz_cx_estado_t estado);

esp_err_t quadro_iniciar(quadro_ao_mudar_t ao_mudar);

/* O relógio do aparelho em ms (desde o boot). */
int64_t quadro_agora_ms(void);

/* Para mexer na conexão: trava, usa, destrava. */
luz_conexao_t *quadro_travar(void);
void quadro_destravar(void);

/* Lê o mapa novo (substitui o anterior e apaga o quadro até o próximo). LUZ_OK ou o erro de luz_mapa_ler. */
int quadro_receber_mapa(const char *json, size_t tamanho);

/* Lê o quadro novo contra o mapa atual. Devolve LUZ_OK; *acesos recebe quantos valem. */
int quadro_receber_quadro(const char *json, size_t tamanho, int *acesos);

/* Esquece mapa e quadro (o fluxo caiu): nada de nicho aceso até o próximo mapa. */
void quadro_esquecer(void);

/* Cópia da versão publicada no mapa atual (false sem mapa). */
bool quadro_versao_publicada(luz_versao_publicada_t *versao);

/* Quando chegou o último evento do fluxo (relógio de quadro_agora_ms); 0 = nenhum desde o boot. */
int64_t quadro_ultimo_evento_ms(void);

/* Nome do módulo no mapa atual (vazio sem mapa). */
void quadro_modulo(char *saida, size_t capacidade);

/* O que as fitas mostram. Fora do normal, o fluxo segue conectado, mas o quadro da API não aparece. */
typedef enum {
    QUADRO_MODO_NORMAL = 0,
    QUADRO_MODO_DEMO,           /* a demo da bancada (luz_demo.h), com o mapa atual */
    QUADRO_MODO_TESTE,          /* todos os LEDs em vermelho, verde e azul (luz_teste_desenhar), sem usar o mapa */
} quadro_modo_t;

/* Passa ao modo seguinte: normal, demo, teste, normal. Sem mapa a demo não tem o que mostrar e é pulada. */
quadro_modo_t quadro_modo_proximo(void);
