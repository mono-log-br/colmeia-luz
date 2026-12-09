/*
 * O que o aparelho guarda: o Wi-Fi do galpão, o endereço da API, o token do pareamento, o nome do módulo e a senha
 * da rede de configuração. Fica na NVS; em produção a NVS é cifrada (sdkconfig.defaults.producao), em
 * desenvolvimento não.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "luz_mapa.h"
#include "luz_pareamento.h"

typedef struct {
    char ssid[33];
    char senha_wifi[65];
    char api[LUZ_URL_MAX];
    char token[LUZ_TOKEN_MAX];
    char modulo[64];
} armazenamento_config_t;

esp_err_t armazenamento_iniciar(void);

/* Lê o que houver; o que faltar vem vazio (a api vem com o padrão do Kconfig). */
esp_err_t armazenamento_ler(armazenamento_config_t *config);

esp_err_t armazenamento_gravar(const armazenamento_config_t *config);

esp_err_t armazenamento_apagar_token(void);

/* Os LEDs da fita de cima do último mapa, para a maré do conectando já no boot (antes de chegar mapa); 0 se nunca
 * veio. */
uint16_t armazenamento_fita_cima(void);

esp_err_t armazenamento_gravar_fita_cima(uint16_t leds);

/* A senha WPA2 da rede de configuração: sorteada na primeira vez e guardada. */
esp_err_t armazenamento_senha_configuracao(char *senha, size_t capacidade);
