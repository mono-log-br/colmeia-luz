#include "luz_desenho.h"

#include <string.h>

static int menor_teto(int a, int b)
{
    if (a < 0) {
        return b;
    }
    if (b < 0) {
        return a;
    }
    return a < b ? a : b;
}

luz_limites_t luz_limites_efetivos(const luz_limites_t *mapa, const luz_limites_t *firmware)
{
    luz_limites_t sem = { -1, -1, -1 };
    if (mapa == NULL) {
        mapa = &sem;
    }
    if (firmware == NULL) {
        firmware = &sem;
    }
    luz_limites_t r = {
        .brilho = menor_teto(mapa->brilho, firmware->brilho),
        .corrente_ma = menor_teto(mapa->corrente_ma, firmware->corrente_ma),
        /* mA por canal não é teto: é a medida do LED. Vale a do mapa; sem ela, a do firmware. */
        .ma_por_canal = mapa->ma_por_canal > 0 ? mapa->ma_por_canal : firmware->ma_por_canal,
    };
    if (r.brilho > 255) {
        r.brilho = 255;
    }
    return r;
}

static int64_t resto(int64_t a, int64_t b)
{
    int64_t r = a % b;
    return r < 0 ? r + b : r;
}

bool luz_ritmo_aceso(luz_ritmo_t ritmo, int64_t agora_ms)
{
    switch (ritmo) {
    case LUZ_RITMO_RAPIDO:
        return resto(agora_ms, 500) < 250;
    case LUZ_RITMO_LENTO:
        return resto(agora_ms, 2000) < 1000;
    default:
        return true;
    }
}

#define PULSO_MS 3000 /* azul pulsando: sobe e desce em 3 s */

void luz_sinal_cor(luz_sinal_t sinal, int64_t agora_ms, uint8_t rgb[3])
{
    rgb[0] = rgb[1] = rgb[2] = 0;
    switch (sinal) {
    case LUZ_SINAL_CONFIGURACAO: {
        /* Triângulo de 15% a 100%. */
        int64_t f = resto(agora_ms, PULSO_MS);
        int64_t meio = PULSO_MS / 2;
        int64_t nivel = f < meio ? f : PULSO_MS - f; /* 0..meio */
        rgb[2] = (uint8_t)(38 + (255 - 38) * nivel / meio);
        break;
    }
    case LUZ_SINAL_CONECTANDO:
        if (luz_ritmo_aceso(LUZ_RITMO_LENTO, agora_ms)) {
            rgb[0] = 0xFF;
            rgb[1] = 0x8C;
        }
        break;
    case LUZ_SINAL_ATUALIZANDO:
        rgb[1] = 0xFF;
        rgb[2] = 0xFF;
        break;
    case LUZ_SINAL_CONECTOU:
        if (luz_ritmo_aceso(LUZ_RITMO_RAPIDO, agora_ms)) {
            rgb[1] = 0xFF;
        }
        break;
    default:
        break;
    }
}

uint16_t luz_fita_cima(const luz_mapa_t *mapa)
{
    if (mapa == NULL || mapa->n_saidas < 1) {
        return 0;
    }
    int ultimo = -1;
    for (int i = 0; i < mapa->n_nichos; i++) {
        const luz_trecho_t *c = &mapa->nichos[i].saida[0].cima;
        if (!c->presente || (int)c->ultimo <= ultimo) {
            continue;
        }
        /* O de cima de um nicho que é o de baixo de outro está numa fita do meio. */
        bool do_meio = false;
        for (int j = 0; j < mapa->n_nichos && !do_meio; j++) {
            const luz_trecho_t *b = &mapa->nichos[j].saida[0].baixo;
            do_meio = b->presente && b->primeiro <= c->ultimo && c->primeiro <= b->ultimo;
        }
        if (!do_meio) {
            ultimo = c->ultimo;
        }
    }
    return ultimo < 0 ? 0 : (uint16_t)(ultimo + 1);
}

/* cubic-bezier(.65, 0, .35, 1): o x da curva vira o t por bissecção e o t vira o y. */
static double suave(double x)
{
    double lo = 0, hi = 1, t = x;
    for (int i = 0; i < 24; i++) {
        t = (lo + hi) / 2;
        double u = 1 - t;
        double bx = 3 * u * u * t * 0.65 + 3 * u * t * t * 0.35 + t * t * t;
        if (bx < x) {
            lo = t;
        } else {
            hi = t;
        }
    }
    double u = 1 - t;
    return 3 * u * t * t + t * t * t;
}

int32_t luz_mare_posicao(int bolinha, int64_t agora_ms, uint16_t leds)
{
    /* Os quadros-chave, em % do ciclo, como na web: a de índice i sai da esquerda em 9-3i, chega à direita em
     * 50-3i, sai de lá em 50+3i e volta à esquerda em 91+3i. */
    int i = bolinha;
    int32_t esquerda = i * LUZ_MARE_PASSO * 1000;
    int32_t direita = ((int32_t)leds - 1 - (LUZ_MARE_BOLINHAS - 1 - i) * LUZ_MARE_PASSO) * 1000;
    double x = (double)resto(agora_ms, LUZ_MARE_CICLO_MS) * 100.0 / LUZ_MARE_CICLO_MS;
    double sai = 9 - 3 * i, chega = 50 - 3 * i, volta = 50 + 3 * i, fim = 91 + 3 * i;
    double p;
    if (x < sai) {
        p = esquerda;
    } else if (x < chega) {
        p = esquerda + (direita - esquerda) * suave((x - sai) / (chega - sai));
    } else if (x < volta) {
        p = direita;
    } else if (x < fim) {
        p = direita + (esquerda - direita) * suave((x - volta) / (fim - volta));
    } else {
        p = esquerda;
    }
    return (int32_t)(p + 0.5);
}

static void somar(uint8_t *rgb, uint16_t leds, int32_t led, const uint8_t cor[3], int32_t milesimos)
{
    if (led < 0 || led >= leds || milesimos <= 0) {
        return;
    }
    for (int c = 0; c < 3; c++) {
        uint8_t v = (uint8_t)((int32_t)cor[c] * milesimos / 1000);
        if (v > rgb[3 * led + c]) {
            rgb[3 * led + c] = v;
        }
    }
}

void luz_mare_desenhar(int64_t agora_ms, const uint8_t cor[3], uint8_t *rgb, uint16_t leds)
{
    for (int i = 0; i < LUZ_MARE_BOLINHAS; i++) {
        int32_t p = luz_mare_posicao(i, agora_ms, leds);
        int32_t led = p / 1000, fracao = p % 1000;
        somar(rgb, leds, led, cor, 1000 - fracao);
        somar(rgb, leds, led + 1, cor, fracao);
    }
}

static void acender(luz_buffer_t *buf, const luz_trecho_t *trecho, const luz_aceso_t *aceso)
{
    if (!trecho->presente) {
        return;
    }
    for (uint32_t i = trecho->primeiro; i <= trecho->ultimo && i < buf->leds; i++) {
        uint8_t *p = &buf->rgb[3 * i];
        if (aceso->r > p[0]) {
            p[0] = aceso->r;
        }
        if (aceso->g > p[1]) {
            p[1] = aceso->g;
        }
        if (aceso->b > p[2]) {
            p[2] = aceso->b;
        }
    }
}

/* Teto de brilho: se o maior canal passa do teto, a cor inteira desce na mesma proporção (o tom não muda). */
static void teto_brilho(uint8_t *p, int brilho)
{
    uint8_t maior = p[0] > p[1] ? p[0] : p[1];
    if (p[2] > maior) {
        maior = p[2];
    }
    if (brilho < 0 || maior <= brilho) {
        return;
    }
    for (int c = 0; c < 3; c++) {
        p[c] = (uint8_t)((uint32_t)p[c] * (uint32_t)brilho / maior);
    }
}

/* Os tetos de brilho e de corrente sobre o que já está nos buffers. Devolve a corrente estimada (mA). */
static uint32_t aplicar_tetos(const luz_limites_t *limites, luz_buffer_t *saidas, int n_saidas)
{
    int brilho = limites != NULL ? limites->brilho : -1;
    uint64_t soma = 0; /* soma dos canais, 0..255 cada */
    for (int s = 0; s < n_saidas; s++) {
        for (uint32_t i = 0; i < (uint32_t)saidas[s].leds * 3; i += 3) {
            uint8_t *p = &saidas[s].rgb[i];
            teto_brilho(p, brilho);
            soma += (uint64_t)p[0] + p[1] + p[2];
        }
    }

    int ma = (limites != NULL && limites->ma_por_canal > 0) ? limites->ma_por_canal : 20;
    /* corrente (mA) = soma * ma / 255 */
    uint64_t corrente_x255 = soma * (uint64_t)ma;
    if (limites != NULL && limites->corrente_ma >= 0) {
        uint64_t teto_x255 = (uint64_t)limites->corrente_ma * 255u;
        if (corrente_x255 > teto_x255) {
            uint64_t nova = 0;
            for (int s = 0; s < n_saidas; s++) {
                for (uint32_t i = 0; i < (uint32_t)saidas[s].leds * 3; i++) {
                    uint8_t *p = &saidas[s].rgb[i];
                    *p = (uint8_t)((uint64_t)*p * teto_x255 / corrente_x255);
                    nova += *p;
                }
            }
            corrente_x255 = nova * (uint64_t)ma;
        }
    }
    return (uint32_t)(corrente_x255 / 255u);
}

uint32_t luz_teste_desenhar(int64_t decorrido_ms, const luz_limites_t *limites, luz_buffer_t *saidas, int n_saidas)
{
    int canal = (int)(resto(decorrido_ms, 3 * LUZ_TESTE_COR_MS) / LUZ_TESTE_COR_MS); /* 0 = R, 1 = G, 2 = B */
    for (int s = 0; s < n_saidas; s++) {
        memset(saidas[s].rgb, 0, (size_t)saidas[s].leds * 3);
        for (uint32_t i = 0; i < saidas[s].leds; i++) {
            saidas[s].rgb[3 * i + (uint32_t)canal] = 0xFF;
        }
    }
    return aplicar_tetos(limites, saidas, n_saidas);
}

uint32_t luz_desenhar(const luz_mapa_t *mapa, const luz_quadro_t *quadro, luz_sinal_t sinal, int64_t agora_ms,
                      const luz_limites_t *limites, luz_buffer_t *saidas, int n_saidas)
{
    for (int s = 0; s < n_saidas; s++) {
        memset(saidas[s].rgb, 0, (size_t)saidas[s].leds * 3);
    }

    bool algum_nicho = false;
    if (mapa != NULL && quadro != NULL) {
        for (int i = 0; i < quadro->n_acesos; i++) {
            const luz_aceso_t *a = &quadro->acesos[i];
            if (a->nicho >= mapa->n_nichos || a->saida >= n_saidas || a->saida >= mapa->n_saidas) {
                continue;
            }
            if (!luz_ritmo_aceso((luz_ritmo_t)a->ritmo, agora_ms)) {
                continue;
            }
            const luz_nicho_lado_t *lado = &mapa->nichos[a->nicho].saida[a->saida];
            luz_buffer_t *buf = &saidas[a->saida];
            acender(buf, &lado->baixo, a);
            if (a->moldura) {
                acender(buf, &lado->cima, a);
            }
            if ((a->r | a->g | a->b) != 0 && (lado->baixo.presente || (a->moldura && lado->cima.presente))) {
                algum_nicho = true;
            }
        }
    }

    uint16_t fita_cima = n_saidas > 0 ? saidas[0].fita_cima : 0;
    if (n_saidas > 0 && fita_cima > saidas[0].leds) {
        fita_cima = saidas[0].leds;
    }
    if (!algum_nicho && sinal == LUZ_SINAL_CONECTANDO && fita_cima >= LUZ_MARE_MIN_LEDS) {
        static const uint8_t ambar[3] = { 0xFF, 0x8C, 0x00 };
        luz_mare_desenhar(agora_ms, ambar, saidas[0].rgb, fita_cima);
    } else if (!algum_nicho && sinal == LUZ_SINAL_CONECTOU && fita_cima >= LUZ_MARE_MIN_LEDS) {
        uint8_t cor[3];
        luz_sinal_cor(sinal, agora_ms, cor);
        for (uint32_t i = 0; i < fita_cima; i++) {
            memcpy(&saidas[0].rgb[3 * i], cor, 3);
        }
    } else if (!algum_nicho && sinal != LUZ_SINAL_APAGADO && n_saidas > 0) {
        uint8_t cor[3];
        luz_sinal_cor(sinal, agora_ms, cor);
        for (uint32_t i = 0; i < LUZ_LEDS_SINAL && i < saidas[0].leds; i++) {
            memcpy(&saidas[0].rgb[3 * i], cor, 3);
        }
    }

    return aplicar_tetos(limites, saidas, n_saidas);
}
