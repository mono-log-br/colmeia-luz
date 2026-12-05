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
    default:
        break;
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

    if (!algum_nicho && sinal != LUZ_SINAL_APAGADO && n_saidas > 0) {
        uint8_t cor[3];
        luz_sinal_cor(sinal, agora_ms, cor);
        for (uint32_t i = 0; i < LUZ_LEDS_SINAL && i < saidas[0].leds; i++) {
            memcpy(&saidas[0].rgb[3 * i], cor, 3);
        }
    }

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
