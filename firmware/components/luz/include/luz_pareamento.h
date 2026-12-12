/*
 * O pareamento: o corpo do pedido, a leitura da resposta e do ProblemDetails, e os campos do formulário da
 * página de configuração.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LUZ_TOKEN_MAX 256

typedef struct {
    char token[LUZ_TOKEN_MAX];
    char cliente[64];
    char galpao[64];
    char modulo[64];
} luz_pareamento_resposta_t;

/* O JSON do POST /api/AparelhoLuz/pareamento. Devolve o tamanho escrito, ou -1 se não couber. */
int luz_pareamento_corpo(const char *codigo, const char *versao, int versao_codigo, const char *mac,
                         const char *placa, char *saida, size_t capacidade);

/* Lê a resposta 200. false se não houver token. */
bool luz_pareamento_resposta(const char *json, size_t tamanho, luz_pareamento_resposta_t *resposta);

/* A mensagem para a página: o "detail" do ProblemDetails, senão o "title", senão um texto pelo status. */
void luz_pareamento_mensagem(int status, const char *json, size_t tamanho, char *saida, size_t capacidade);

/* Um campo de um corpo application/x-www-form-urlencoded, já decodificado ('+' e %XX). */
bool luz_form_campo(const char *corpo, const char *nome, char *saida, size_t capacidade);

/* Escapa &, <, >, " e ' para HTML. Devolve o tamanho escrito (corta se não couber, sem cortar uma entidade). */
size_t luz_html_escapar(const char *texto, char *saida, size_t capacidade);

/* O servidor de um endereço da API, para mostrar na página: "https://app.mono.log.br/" dá "app.mono.log.br",
 * "http://192.168.0.5:5000" dá "192.168.0.5:5000" (sem o esquema e sem caminho). Devolve o tamanho escrito. */
size_t luz_api_servidor(const char *api, char *saida, size_t capacidade);

/* Os dois endereços são a mesma API, sem contar maiúsculas e as barras do fim. */
bool luz_api_mesma(const char *a, const char *b);

/* Lê o próximo caractere UTF-8 (para a fonte da tela). Avança *texto; devolve 0 no fim, '?' se inválido. */
uint32_t luz_utf8_proximo(const char **texto);

#ifdef __cplusplus
}
#endif
