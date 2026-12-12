/*
 * A configuração por Bluetooth: os pedidos e as respostas em JSON do ponto "mono" (PROTOCOLO.md) e o texto do QR que a
 * tela mostra. Cada resposta cabe num atributo do Bluetooth (LUZ_CFG_RESPOSTA_MAX).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "luz_mapa.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LUZ_CFG_RESPOSTA_MAX 512

typedef enum {
    LUZ_CFG_INVALIDO = 0,
    LUZ_CFG_INFO,       /* quem é o aparelho */
    LUZ_CFG_REDES,      /* as redes Wi-Fi que ele enxerga */
    LUZ_CFG_CONFIGURAR, /* Wi-Fi, servidor e código: conecta, pareia e grava */
    LUZ_CFG_ESTADO,     /* como vai a configuração */
} luz_cfg_op_t;

typedef struct {
    luz_cfg_op_t op;
    bool de_novo;       /* redes: busca outra vez */
    char ssid[33];      /* configurar: vazio = fica o Wi-Fi que já está gravado */
    char senha[65];
    char api[LUZ_URL_MAX];
    char codigo[32];
} luz_cfg_pedido_t;

/* Lê um pedido. false se não é JSON, se a op não existe ou se um campo não é texto ou não cabe. */
bool luz_cfg_ler(const char *json, size_t tamanho, luz_cfg_pedido_t *pedido);

/* As respostas: devolvem o tamanho escrito, ou -1 se não couber. */
int luz_cfg_info(const char *versao, const char *placa, const char *modulo, const char *ssid, const char *api,
                 char *saida, size_t capacidade);
int luz_cfg_estado(const char *estado, const char *mensagem, char *saida, size_t capacidade);

typedef struct {
    char ssid[33];
    int rssi;
} luz_cfg_rede_t;

/* As redes na ordem em que vêm (a do sinal), sem as repetidas e as sem nome, até onde couber. */
int luz_cfg_redes(const luz_cfg_rede_t *redes, int n, bool buscando, char *saida, size_t capacidade);

/* O QR da tela: "LUZ:E3B4:SWUHAURT", o fim do nome da rede (mono-colmeia-e3b4) e a senha dela, em maiúsculas para o
 * QR ficar no menor tamanho (versão 1). Quem lê volta os dois para minúsculas. */
int luz_cfg_qr(const char *rede, const char *senha, char *saida, size_t capacidade);

#ifdef __cplusplus
}
#endif
