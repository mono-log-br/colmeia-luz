/*
 * A máquina de estados da conexão com a API: respostas do fluxo (401, 404, outros), quedas, espera exponencial
 * com sorteio, o "retry:" do fluxo, o cão de guarda de 70 s sem evento e a carência da reconexão: o fluxo que cai
 * saudável (a API o encerra a cada poucos minutos) mantém o último quadro por até LUZ_CARENCIA_MS enquanto reconecta,
 * nunca além dos 70 s desde o último evento. Não tem relógio nem sorteio próprios:
 * quem chama passa o tempo (ms) e um número sorteado.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "luz_desenho.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LUZ_SEM_NOTICIA_MS 70000
#define LUZ_CARENCIA_MS 10000
#define LUZ_ESPERA_404_MS 60000
#define LUZ_ESPERA_BASE_MS 1000
#define LUZ_ESPERA_MAX_MS 30000
#define LUZ_SORTEIO_MAX_PERMIL 200 /* até 20% a mais */
#define LUZ_CONECTOU_MS 1000 /* a fita de cima pisca verde por este tempo quando conecta */

typedef enum {
    LUZ_CX_CONFIGURACAO = 0,
    LUZ_CX_CONECTANDO,
    LUZ_CX_CONECTADO,
    LUZ_CX_SEM_NOTICIA,
    LUZ_CX_ATUALIZANDO,
} luz_cx_estado_t;

typedef enum {
    LUZ_CX_SEGUIR = 0,      /* 200: ler o fluxo */
    LUZ_CX_ESPERAR,         /* esperar *espera_ms e tentar de novo */
    LUZ_CX_APAGAR_TOKEN,    /* 401: apagar o token e voltar ao modo de configuração */
} luz_cx_acao_t;

typedef struct {
    luz_cx_estado_t estado;
    bool aberta;            /* resposta 200 recebida, lendo o fluxo */
    bool tem_mapa;          /* recebeu o mapa nesta conexão */
    int64_t ultimo_evento_ms;
    unsigned tentativas;    /* falhas seguidas desde o último evento */
    uint32_t retry_ms;      /* do "retry:" do fluxo; 0 = não veio */
    int64_t carencia_ate_ms; /* depois da queda, mantém o último quadro até aqui; 0 = sem carência */
    int64_t conectou_ms;    /* quando chegou o mapa depois de um conectando à vista; -1 = não pisca */
} luz_conexao_t;

void luz_cx_iniciar(luz_conexao_t *cx);
void luz_cx_configuracao(luz_conexao_t *cx);
void luz_cx_atualizando(luz_conexao_t *cx);

/* A resposta HTTP do pedido do fluxo. sorteio: qualquer número sorteado (usa-se o resto). */
luz_cx_acao_t luz_cx_resposta(luz_conexao_t *cx, int status, int64_t agora_ms, uint32_t sorteio,
                              uint32_t *espera_ms);

/* Um evento qualquer chegou (todo evento é notícia). */
void luz_cx_evento(luz_conexao_t *cx, int64_t agora_ms);

/* O mapa desta conexão foi lido. Fora da carência (a reconexão de sempre, que não aparece), é a hora em que
 * conectou: o sinal de conectou vale por LUZ_CONECTOU_MS. */
void luz_cx_mapa(luz_conexao_t *cx, int64_t agora_ms);

void luz_cx_retry(luz_conexao_t *cx, uint32_t retry_ms);

/* O fluxo caiu (erro, fim, ou o cão de guarda o derrubou); devolve a espera até tentar de novo. Conectado e com mapa,
 * abre a carência (até LUZ_CARENCIA_MS, nunca além dos 70 s do último evento); senão, apaga tudo. */
uint32_t luz_cx_queda(luz_conexao_t *cx, int64_t agora_ms, uint32_t sorteio);

/* Na carência: o último mapa e o último quadro continuam valendo (quem chama não os esquece). */
bool luz_cx_em_carencia(const luz_conexao_t *cx, int64_t agora_ms);

/* Cão de guarda: true quando o fluxo está aberto e passou 70 s sem evento (quem chama derruba a conexão). */
bool luz_cx_vencido(const luz_conexao_t *cx, int64_t agora_ms);

/* A espera da próxima tentativa (1, 2, 4, 8, 16, 30 s, ou a partir do retry:), mais o sorteio. Conta a tentativa. */
uint32_t luz_cx_espera(luz_conexao_t *cx, uint32_t sorteio);

bool luz_cx_pode_acender(const luz_conexao_t *cx, int64_t agora_ms);
luz_sinal_t luz_cx_sinal(const luz_conexao_t *cx, int64_t agora_ms);
const char *luz_cx_nome(luz_cx_estado_t estado);

#ifdef __cplusplus
}
#endif
