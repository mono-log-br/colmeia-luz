#include <stdlib.h>

#include "luz_sse.h"
#include "teste.h"

#define MAX_EVENTOS 16

typedef struct {
    int n;
    char tipo[MAX_EVENTOS][LUZ_SSE_TIPO_MAX];
    char dados[MAX_EVENTOS][512];
    uint32_t retry;
    int retries;
} coleta_t;

static void ao_evento(void *ctx, const char *tipo, const char *dados, size_t tam)
{
    coleta_t *c = ctx;
    if (c->n < MAX_EVENTOS) {
        snprintf(c->tipo[c->n], sizeof(c->tipo[0]), "%s", tipo);
        snprintf(c->dados[c->n], sizeof(c->dados[0]), "%.*s", (int)tam, dados);
        CONFERIR_INT(strlen(dados), tam);
    }
    c->n++;
}

static void ao_retry(void *ctx, uint32_t ms)
{
    coleta_t *c = ctx;
    c->retry = ms;
    c->retries++;
}

static char buffer[1024];

static void ler(luz_sse_t *sse, coleta_t *c, const char *texto, size_t capacidade)
{
    memset(c, 0, sizeof(*c));
    luz_sse_iniciar(sse, buffer, capacidade, ao_evento, ao_retry, c);
    luz_sse_alimentar(sse, texto, strlen(texto));
}

TESTE(sse_eventos_simples)
{
    luz_sse_t sse;
    coleta_t c;
    ler(&sse, &c, "event: mapa\ndata: {\"a\":1}\n\nevent: batimento\ndata: {}\n\n", sizeof(buffer));
    CONFERIR_INT(2, c.n);
    CONFERIR_TEXTO("mapa", c.tipo[0]);
    CONFERIR_TEXTO("{\"a\":1}", c.dados[0]);
    CONFERIR_TEXTO("batimento", c.tipo[1]);
    CONFERIR_TEXTO("{}", c.dados[1]);
}

TESTE(sse_dados_em_varias_linhas_e_tipo_padrao)
{
    luz_sse_t sse;
    coleta_t c;
    ler(&sse, &c, "data: um\ndata:dois\ndata\ndata:  tres\n\n", sizeof(buffer));
    CONFERIR_INT(1, c.n);
    CONFERIR_TEXTO("message", c.tipo[0]);
    CONFERIR_TEXTO("um\ndois\n\n tres", c.dados[0]);
}

TESTE(sse_fins_de_linha_crlf_e_cr)
{
    luz_sse_t sse;
    coleta_t c;
    ler(&sse, &c, "event: quadro\r\ndata: a\r\n\r\nevent: mapa\rdata: b\r\rdata: c\n\n", sizeof(buffer));
    CONFERIR_INT(3, c.n);
    CONFERIR_TEXTO("quadro", c.tipo[0]);
    CONFERIR_TEXTO("a", c.dados[0]);
    CONFERIR_TEXTO("mapa", c.tipo[1]);
    CONFERIR_TEXTO("b", c.dados[1]);
    CONFERIR_TEXTO("message", c.tipo[2]); /* o tipo não passa de um evento para o outro */
    CONFERIR_TEXTO("c", c.dados[2]);
}

TESTE(sse_comentarios_retry_e_campos_desconhecidos)
{
    luz_sse_t sse;
    coleta_t c;
    ler(&sse, &c, ": ping\n\nretry: 2500\nid: 7\nfoo: bar\nretry: 12x\nevent: batimento\ndata: {}\n\n",
        sizeof(buffer));
    CONFERIR_INT(1, c.n);
    CONFERIR_TEXTO("batimento", c.tipo[0]);
    CONFERIR_INT(1, c.retries); /* o "12x" é ignorado */
    CONFERIR_INT(2500, c.retry);
}

TESTE(sse_sem_data_nao_despacha)
{
    luz_sse_t sse;
    coleta_t c;
    ler(&sse, &c, "event: mapa\n\n\n\ndata: x\n", sizeof(buffer));
    CONFERIR_INT(0, c.n); /* o último não terminou (falta a linha em branco) */
}

/* O mesmo fluxo, cortado em pedaços de todos os tamanhos e em cortes sorteados, dá os mesmos eventos. */
TESTE(sse_quebrado_em_pedacos_arbitrarios)
{
    const char *fluxo = ": oi\r\nevent: mapa\r\ndata: {\"dsModulo\":\"Z9\",\r\ndata: \"x\":1}\r\n\r\n"
                        "event: quadro\ndata: {\"seq\":1,\"acesos\":[]}\n\nretry: 3000\r"
                        "event: batimento\rdata: {}\r\r";
    size_t tam = strlen(fluxo);
    srand(1234);
    for (int rodada = 0; rodada < 400; rodada++) {
        luz_sse_t sse;
        coleta_t c;
        memset(&c, 0, sizeof(c));
        luz_sse_iniciar(&sse, buffer, sizeof(buffer), ao_evento, ao_retry, &c);
        size_t i = 0;
        while (i < tam) {
            size_t pedaco = rodada < 40 ? (size_t)(rodada % 40) + 1 : (size_t)(rand() % 9) + 1;
            if (i + pedaco > tam) {
                pedaco = tam - i;
            }
            luz_sse_alimentar(&sse, fluxo + i, pedaco);
            i += pedaco;
        }
        CONFERIR_INT(3, c.n);
        CONFERIR_TEXTO("mapa", c.tipo[0]);
        CONFERIR_TEXTO("{\"dsModulo\":\"Z9\",\n\"x\":1}", c.dados[0]);
        CONFERIR_TEXTO("quadro", c.tipo[1]);
        CONFERIR_TEXTO("{\"seq\":1,\"acesos\":[]}", c.dados[1]);
        CONFERIR_TEXTO("batimento", c.tipo[2]);
        CONFERIR_INT(3000, c.retry);
        if (teste_falhas > 0) {
            break;
        }
    }
}

TESTE(sse_evento_grande_demais_e_descartado)
{
    luz_sse_t sse;
    coleta_t c;
    ler(&sse, &c, "event: mapa\ndata: 0123456789abcdef\n\nevent: quadro\ndata: ok\n\n", 10);
    CONFERIR_INT(1, c.n);
    CONFERIR_TEXTO("quadro", c.tipo[0]);
    CONFERIR_TEXTO("ok", c.dados[0]);
    CONFERIR_INT(1, sse.descartados);
}

TESTE(sse_reiniciar_esquece_o_evento_pela_metade)
{
    luz_sse_t sse;
    coleta_t c;
    ler(&sse, &c, "event: mapa\ndata: pela metade", sizeof(buffer));
    luz_sse_reiniciar(&sse);
    luz_sse_alimentar(&sse, "data: novo\n\n", 12);
    CONFERIR_INT(1, c.n);
    CONFERIR_TEXTO("message", c.tipo[0]);
    CONFERIR_TEXTO("novo", c.dados[0]);
}

void testes_sse(void)
{
    RODAR(sse_eventos_simples);
    RODAR(sse_dados_em_varias_linhas_e_tipo_padrao);
    RODAR(sse_fins_de_linha_crlf_e_cr);
    RODAR(sse_comentarios_retry_e_campos_desconhecidos);
    RODAR(sse_sem_data_nao_despacha);
    RODAR(sse_quebrado_em_pedacos_arbitrarios);
    RODAR(sse_evento_grande_demais_e_descartado);
    RODAR(sse_reiniciar_esquece_o_evento_pela_metade);
}
