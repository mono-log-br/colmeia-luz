#include "luz_conexao.h"

void luz_cx_iniciar(luz_conexao_t *cx)
{
    cx->estado = LUZ_CX_CONECTANDO;
    cx->aberta = false;
    cx->tem_mapa = false;
    cx->ultimo_evento_ms = 0;
    cx->tentativas = 0;
    cx->retry_ms = 0;
    cx->carencia_ate_ms = 0;
    cx->conectou_ms = -1;
}

void luz_cx_configuracao(luz_conexao_t *cx)
{
    cx->estado = LUZ_CX_CONFIGURACAO;
    cx->aberta = false;
    cx->tem_mapa = false;
    cx->carencia_ate_ms = 0;
}

void luz_cx_atualizando(luz_conexao_t *cx)
{
    cx->estado = LUZ_CX_ATUALIZANDO;
    cx->carencia_ate_ms = 0;
}

uint32_t luz_cx_espera(luz_conexao_t *cx, uint32_t sorteio)
{
    uint32_t base = cx->retry_ms > 0 ? cx->retry_ms : LUZ_ESPERA_BASE_MS;
    uint32_t teto = cx->retry_ms > LUZ_ESPERA_MAX_MS ? cx->retry_ms : LUZ_ESPERA_MAX_MS;
    uint32_t espera = base;
    for (unsigned i = 0; i < cx->tentativas && espera < teto; i++) {
        espera *= 2;
    }
    if (espera > teto) {
        espera = teto;
    }
    if (cx->tentativas < 1000) {
        cx->tentativas++;
    }
    uint32_t permil = sorteio % (LUZ_SORTEIO_MAX_PERMIL + 1);
    return espera + (uint32_t)((uint64_t)espera * permil / 1000u);
}

luz_cx_acao_t luz_cx_resposta(luz_conexao_t *cx, int status, int64_t agora_ms, uint32_t sorteio,
                              uint32_t *espera_ms)
{
    *espera_ms = 0;
    cx->tem_mapa = false;
    if (status == 200) {
        cx->aberta = true;
        cx->ultimo_evento_ms = agora_ms; /* o cão de guarda conta a partir da resposta */
        return LUZ_CX_SEGUIR;
    }
    cx->aberta = false;
    if (status == 401) {
        luz_cx_configuracao(cx);
        return LUZ_CX_APAGAR_TOKEN;
    }
    if (cx->estado != LUZ_CX_SEM_NOTICIA) {
        cx->estado = LUZ_CX_CONECTANDO;
    }
    if (status == 404) {
        *espera_ms = LUZ_ESPERA_404_MS;
        return LUZ_CX_ESPERAR;
    }
    *espera_ms = luz_cx_espera(cx, sorteio);
    return LUZ_CX_ESPERAR;
}

void luz_cx_evento(luz_conexao_t *cx, int64_t agora_ms)
{
    cx->ultimo_evento_ms = agora_ms;
    cx->tentativas = 0;
    if (cx->estado != LUZ_CX_ATUALIZANDO) {
        cx->estado = LUZ_CX_CONECTADO;
    }
}

void luz_cx_mapa(luz_conexao_t *cx, int64_t agora_ms)
{
    cx->conectou_ms = luz_cx_em_carencia(cx, agora_ms) ? -1 : agora_ms;
    cx->tem_mapa = true;
    cx->carencia_ate_ms = 0; /* o mapa novo substitui o que a carência segurava */
}

void luz_cx_retry(luz_conexao_t *cx, uint32_t retry_ms)
{
    cx->retry_ms = retry_ms;
}

uint32_t luz_cx_queda(luz_conexao_t *cx, int64_t agora_ms, uint32_t sorteio)
{
    if (cx->estado == LUZ_CX_CONECTADO && cx->aberta && cx->tem_mapa) {
        int64_t ate = agora_ms + LUZ_CARENCIA_MS;
        int64_t limite = cx->ultimo_evento_ms + LUZ_SEM_NOTICIA_MS;
        cx->carencia_ate_ms = ate < limite ? ate : limite;
        if (cx->carencia_ate_ms <= agora_ms) {
            cx->carencia_ate_ms = 0;
        }
    } else if (!luz_cx_em_carencia(cx, agora_ms)) {
        cx->carencia_ate_ms = 0;
    }
    cx->aberta = false;
    cx->tem_mapa = false;
    if (cx->estado == LUZ_CX_CONECTADO) {
        cx->estado = LUZ_CX_SEM_NOTICIA;
    } else if (cx->estado != LUZ_CX_SEM_NOTICIA && cx->estado != LUZ_CX_ATUALIZANDO) {
        cx->estado = LUZ_CX_CONECTANDO;
    }
    return luz_cx_espera(cx, sorteio);
}

bool luz_cx_vencido(const luz_conexao_t *cx, int64_t agora_ms)
{
    return cx->aberta && agora_ms - cx->ultimo_evento_ms >= LUZ_SEM_NOTICIA_MS;
}

bool luz_cx_em_carencia(const luz_conexao_t *cx, int64_t agora_ms)
{
    return cx->carencia_ate_ms > 0 && agora_ms < cx->carencia_ate_ms;
}

bool luz_cx_pode_acender(const luz_conexao_t *cx, int64_t agora_ms)
{
    return (cx->estado == LUZ_CX_CONECTADO && cx->aberta && cx->tem_mapa) || luz_cx_em_carencia(cx, agora_ms);
}

luz_sinal_t luz_cx_sinal(const luz_conexao_t *cx, int64_t agora_ms)
{
    if (luz_cx_em_carencia(cx, agora_ms)) {
        return LUZ_SINAL_APAGADO; /* reconectando dentro da carência: nada de âmbar */
    }
    switch (cx->estado) {
    case LUZ_CX_CONFIGURACAO:
        return LUZ_SINAL_CONFIGURACAO;
    case LUZ_CX_ATUALIZANDO:
        return LUZ_SINAL_ATUALIZANDO;
    case LUZ_CX_CONECTADO:
        if (cx->tem_mapa && cx->conectou_ms >= 0 && agora_ms >= cx->conectou_ms &&
            agora_ms - cx->conectou_ms < LUZ_CONECTOU_MS) {
            return LUZ_SINAL_CONECTOU;
        }
        return LUZ_SINAL_APAGADO;
    default:
        return LUZ_SINAL_CONECTANDO;
    }
}

const char *luz_cx_nome(luz_cx_estado_t estado)
{
    switch (estado) {
    case LUZ_CX_CONFIGURACAO:
        return "configuracao";
    case LUZ_CX_CONECTANDO:
        return "conectando";
    case LUZ_CX_CONECTADO:
        return "conectado";
    case LUZ_CX_SEM_NOTICIA:
        return "sem noticia";
    case LUZ_CX_ATUALIZANDO:
        return "atualizando";
    }
    return "?";
}
