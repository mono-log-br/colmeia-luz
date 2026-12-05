/*
 * Leitor incremental de Server-Sent Events (o formato do WHATWG), sem alocação: recebe os bytes como chegam,
 * em pedaços de qualquer tamanho, e chama ao_evento a cada evento completo.
 *
 * - Fim de linha: CRLF, LF ou CR (o CR e o LF podem chegar em pedaços diferentes).
 * - "event:" dá o tipo (padrão "message"); "data:" em várias linhas é juntado com '\n'; "retry:" só com dígitos;
 *   linha começando com ':' é comentário; campo desconhecido é ignorado; um espaço depois do ':' é tirado.
 * - Linha em branco despacha o evento, se houve ao menos uma linha "data".
 * - Dados maiores que a capacidade: o evento é descartado (conta em descartados) e o leitor segue no seguinte.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LUZ_SSE_TIPO_MAX 32
#define LUZ_SSE_CAMPO_MAX 16
#define LUZ_SSE_VALOR_MAX 32

typedef void (*luz_sse_ao_evento_t)(void *contexto, const char *tipo, const char *dados, size_t tamanho);
typedef void (*luz_sse_ao_retry_t)(void *contexto, uint32_t retry_ms);

typedef struct {
    /* Configuração. */
    char *dados;              /* buffer dos dados, dado por quem usa */
    size_t capacidade;        /* tamanho do buffer (um byte vai para o '\0') */
    luz_sse_ao_evento_t ao_evento;
    luz_sse_ao_retry_t ao_retry; /* pode ser NULL */
    void *contexto;

    /* Estado. */
    int estado;
    bool ultimo_cr;
    char campo[LUZ_SSE_CAMPO_MAX];
    size_t campo_tam;
    bool campo_estourou;
    int destino;              /* para onde vai o valor da linha atual */
    char valor[LUZ_SSE_VALOR_MAX];
    size_t valor_tam;
    char tipo[LUZ_SSE_TIPO_MAX];
    size_t dados_tam;
    unsigned linhas_dados;
    bool dados_estouraram;
    unsigned descartados;
} luz_sse_t;

void luz_sse_iniciar(luz_sse_t *sse, char *buffer, size_t capacidade, luz_sse_ao_evento_t ao_evento,
                     luz_sse_ao_retry_t ao_retry, void *contexto);

/* Recomeça do zero (nova conexão), mantendo a configuração. */
void luz_sse_reiniciar(luz_sse_t *sse);

void luz_sse_alimentar(luz_sse_t *sse, const char *bytes, size_t tamanho);

#ifdef __cplusplus
}
#endif
