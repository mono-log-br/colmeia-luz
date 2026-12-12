/*
 * O Wi-Fi: a conexão com a rede do galpão (com reconexão sozinha) e o modo de configuração (a rede própria
 * mono-colmeia-xxxx e a página em 192.168.4.1).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "armazenamento.h"
#include "esp_err.h"

/* Conecta na rede do galpão e fica reconectando quando cair. */
esp_err_t wifi_conectar(const char *ssid, const char *senha);

/* Para a tela: true com IP na rede do galpão, e então o sinal (dBm) e o IP em texto. */
bool wifi_situacao(int *rssi_dbm, char *ip, size_t capacidade);

/* Espera ter IP. */
void wifi_esperar_conexao(void);

typedef struct {
    char rede[33];      /* mono-colmeia-xxxx */
    char senha[16];
    bool bluetooth;     /* o coletor pode configurar: a tela mostra o QR */
    const char *mensagem; /* o que está acontecendo ("Conectando no Wi-Fi..."), ou NULL */
} wifi_configuracao_info_t;

typedef void (*wifi_ao_configuracao_t)(const wifi_configuracao_info_t *info);

/* Abre a rede de configuração e a página; ao terminar bem, grava e reinicia. Não volta. */
void wifi_modo_configuracao(const armazenamento_config_t *atual, wifi_ao_configuracao_t ao_mostrar);

/* Partes internas do componente. */
esp_err_t wifi_preparar(bool com_ponto_de_acesso);
void wifi_reconectar_sozinho(bool sim);
bool wifi_esperar_conexao_ms(int ms);
void wifi_nome_configuracao(char *nome, size_t capacidade);
void wifi_copiar_campo(uint8_t *campo, size_t capacidade, const char *texto);
