/*
 * O mapa (que LEDs são de qual nicho) e o quadro (o que acende), lidos do JSON do fluxo. Ver o PROTOCOLO.md.
 * Tudo em tamanho fixo: um mapa ocupa uns 12 KB e um quadro uns 4 KB.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LUZ_MAX_SAIDAS 2
#define LUZ_MAX_NICHOS 256
#define LUZ_MAX_ACESOS 512
#define LUZ_CODIGO_MAX 8
#define LUZ_MODULO_MAX 48
#define LUZ_URL_MAX 192
#define LUZ_MAX_LEDS_SAIDA 4096

enum {
    LUZ_OK = 0,
    LUZ_ERRO_JSON = -1,     /* não é JSON ou não é objeto */
    LUZ_ERRO_CAMPO = -2,    /* falta campo obrigatório ou tipo errado */
    LUZ_ERRO_TAMANHO = -3,  /* passa dos limites fixos */
};

typedef struct {
    bool presente;
    uint16_t primeiro;      /* sempre primeiro <= ultimo (o mapa pode vir invertido) */
    uint16_t ultimo;
} luz_trecho_t;

typedef struct {
    bool presente;
    luz_trecho_t cima;      /* "c" */
    luz_trecho_t baixo;     /* "b" */
} luz_nicho_lado_t;

typedef struct {
    char codigo[LUZ_CODIGO_MAX];
    luz_nicho_lado_t saida[LUZ_MAX_SAIDAS]; /* pela ordem das saídas do mapa, não pela letra do lado */
} luz_nicho_t;

typedef struct {
    char lado;              /* 'F' ou 'T' */
    uint16_t leds;
} luz_saida_t;

typedef struct {
    int brilho;             /* 0 a 255; -1 = não veio */
    int corrente_ma;        /* -1 = não veio */
    int ma_por_canal;       /* -1 = não veio */
} luz_limites_t;

typedef struct {
    bool presente;          /* false quando "versao" vem null ou falta */
    int atual;
    int minima;
    char url[LUZ_URL_MAX];
    char sha256[65];
} luz_versao_publicada_t;

typedef struct {
    char modulo[LUZ_MODULO_MAX];
    int n_saidas;
    luz_saida_t saidas[LUZ_MAX_SAIDAS];
    int n_nichos;
    luz_nicho_t nichos[LUZ_MAX_NICHOS];
    luz_limites_t limites;
    luz_versao_publicada_t versao;
    int trechos_ignorados;  /* trechos fora da saída ou de lado que a saída não tem */
} luz_mapa_t;

typedef enum {
    LUZ_RITMO_FIXO = 0,     /* "F" */
    LUZ_RITMO_RAPIDO = 1,   /* "P": 250 ms aceso, 250 ms apagado */
    LUZ_RITMO_LENTO = 2,    /* "L": 1 s aceso, 1 s apagado */
} luz_ritmo_t;

typedef struct {
    uint16_t nicho;         /* índice em mapa->nichos */
    uint8_t saida;          /* índice em mapa->saidas */
    bool moldura;           /* "M": cima e baixo; "B": só baixo */
    uint8_t r, g, b;
    uint8_t ritmo;          /* luz_ritmo_t */
} luz_aceso_t;

typedef struct {
    long seq;
    int n_acesos;
    luz_aceso_t acesos[LUZ_MAX_ACESOS];
    int ignorados;          /* nicho ou lado que o mapa não tem, ou item malformado */
} luz_quadro_t;

int luz_mapa_ler(const char *json, size_t tamanho, luz_mapa_t *mapa);
int luz_mapa_saida_do_lado(const luz_mapa_t *mapa, char lado);
int luz_mapa_nicho(const luz_mapa_t *mapa, const char *codigo);

/* Lê o quadro contra o mapa atual: o que o mapa não tem é ignorado (e contado). */
int luz_quadro_ler(const char *json, size_t tamanho, const luz_mapa_t *mapa, luz_quadro_t *quadro);

#ifdef __cplusplus
}
#endif
