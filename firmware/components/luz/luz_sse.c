#include "luz_sse.h"

#include <string.h>

enum { INICIO_LINHA, CAMPO, ESPACO, VALOR, COMENTARIO };
enum { DESTINO_NENHUM, DESTINO_DADOS, DESTINO_VALOR };

static void limpar_evento(luz_sse_t *sse)
{
    sse->dados_tam = 0;
    sse->linhas_dados = 0;
    sse->dados_estouraram = false;
    sse->tipo[0] = '\0';
    if (sse->capacidade > 0) {
        sse->dados[0] = '\0';
    }
}

static void limpar_linha(luz_sse_t *sse)
{
    sse->estado = INICIO_LINHA;
    sse->campo_tam = 0;
    sse->campo_estourou = false;
    sse->valor_tam = 0;
    sse->destino = DESTINO_NENHUM;
}

void luz_sse_iniciar(luz_sse_t *sse, char *buffer, size_t capacidade, luz_sse_ao_evento_t ao_evento,
                     luz_sse_ao_retry_t ao_retry, void *contexto)
{
    memset(sse, 0, sizeof(*sse));
    sse->dados = buffer;
    sse->capacidade = capacidade;
    sse->ao_evento = ao_evento;
    sse->ao_retry = ao_retry;
    sse->contexto = contexto;
    luz_sse_reiniciar(sse);
}

void luz_sse_reiniciar(luz_sse_t *sse)
{
    sse->ultimo_cr = false;
    limpar_linha(sse);
    limpar_evento(sse);
}

static bool campo_e(const luz_sse_t *sse, const char *nome)
{
    return !sse->campo_estourou && sse->campo_tam == strlen(nome) && memcmp(sse->campo, nome, sse->campo_tam) == 0;
}

static void anexar_dado(luz_sse_t *sse, char c)
{
    if (sse->dados_estouraram) {
        return;
    }
    if (sse->dados_tam + 1 >= sse->capacidade) {
        sse->dados_estouraram = true;
        return;
    }
    sse->dados[sse->dados_tam++] = c;
}

/* Terminou o nome do campo (achou ':' ou o fim da linha): decide para onde vai o valor. */
static void comecar_valor(luz_sse_t *sse)
{
    if (campo_e(sse, "data")) {
        if (sse->linhas_dados > 0) {
            anexar_dado(sse, '\n');
        }
        sse->linhas_dados++;
        sse->destino = DESTINO_DADOS;
    } else if (campo_e(sse, "event") || campo_e(sse, "retry")) {
        sse->destino = DESTINO_VALOR;
    } else {
        sse->destino = DESTINO_NENHUM; /* "id" e campos desconhecidos: o aparelho não usa */
    }
}

static void anexar_valor(luz_sse_t *sse, char c)
{
    if (sse->destino == DESTINO_DADOS) {
        anexar_dado(sse, c);
    } else if (sse->destino == DESTINO_VALOR) {
        if (sse->valor_tam + 1 < LUZ_SSE_VALOR_MAX) {
            sse->valor[sse->valor_tam++] = c;
        } else {
            sse->destino = DESTINO_NENHUM; /* valor grande demais para event/retry: ignora o campo */
            sse->valor_tam = 0;
        }
    }
}

static void despachar(luz_sse_t *sse)
{
    if (sse->linhas_dados > 0) {
        if (sse->dados_estouraram) {
            sse->descartados++;
        } else {
            sse->dados[sse->dados_tam] = '\0';
            const char *tipo = sse->tipo[0] != '\0' ? sse->tipo : "message";
            if (sse->ao_evento != NULL) {
                sse->ao_evento(sse->contexto, tipo, sse->dados, sse->dados_tam);
            }
        }
    }
    limpar_evento(sse);
}

static void fim_de_linha(luz_sse_t *sse)
{
    switch (sse->estado) {
    case INICIO_LINHA:
        despachar(sse);
        break;
    case CAMPO:
        comecar_valor(sse); /* campo sem ':': valor vazio */
        /* fall through */
    case ESPACO:
    case VALOR:
        if (sse->destino == DESTINO_VALOR) {
            sse->valor[sse->valor_tam] = '\0';
            if (campo_e(sse, "event")) {
                memcpy(sse->tipo, sse->valor, sse->valor_tam + 1);
            } else if (campo_e(sse, "retry") && sse->valor_tam > 0) {
                uint32_t ms = 0;
                bool so_digitos = true;
                for (size_t i = 0; i < sse->valor_tam; i++) {
                    char c = sse->valor[i];
                    if (c < '0' || c > '9' || ms > 400000000u) {
                        so_digitos = false;
                        break;
                    }
                    ms = ms * 10 + (uint32_t)(c - '0');
                }
                if (so_digitos && sse->ao_retry != NULL) {
                    sse->ao_retry(sse->contexto, ms);
                }
            }
        }
        break;
    default:
        break;
    }
    limpar_linha(sse);
}

void luz_sse_alimentar(luz_sse_t *sse, const char *bytes, size_t tamanho)
{
    for (size_t i = 0; i < tamanho; i++) {
        char c = bytes[i];
        if (c == '\n' && sse->ultimo_cr) {
            sse->ultimo_cr = false;
            continue;
        }
        sse->ultimo_cr = false;
        if (c == '\r' || c == '\n') {
            fim_de_linha(sse);
            sse->ultimo_cr = (c == '\r');
            continue;
        }
        switch (sse->estado) {
        case INICIO_LINHA:
            if (c == ':') {
                sse->estado = COMENTARIO;
            } else {
                sse->campo[0] = c;
                sse->campo_tam = 1;
                sse->estado = CAMPO;
            }
            break;
        case CAMPO:
            if (c == ':') {
                comecar_valor(sse);
                sse->estado = ESPACO;
            } else if (sse->campo_tam + 1 < LUZ_SSE_CAMPO_MAX) {
                sse->campo[sse->campo_tam++] = c;
            } else {
                sse->campo_estourou = true;
            }
            break;
        case ESPACO:
            sse->estado = VALOR;
            if (c == ' ') {
                break;
            }
            anexar_valor(sse, c);
            break;
        case VALOR:
            anexar_valor(sse, c);
            break;
        default: /* COMENTARIO */
            break;
        }
    }
}
