/*
 * O fluxo de eventos (SSE) da API: GET /api/AparelhoLuz/eventos com o token, o leitor SSE incremental, a
 * reconexão com espera exponencial e sorteio, o cão de guarda de 70 s, e a regra de atualização.
 */
#pragma once

typedef enum {
    FLUXO_TOKEN_RECUSADO, /* 401: apagar o token e voltar ao modo de configuração */
    FLUXO_ATUALIZADO,     /* atualização gravada: reiniciar */
} fluxo_resultado_t;

/* Roda até um dos resultados acima (não volta por queda de rede: reconecta sozinho). */
fluxo_resultado_t fluxo_executar(const char *api, const char *token);
