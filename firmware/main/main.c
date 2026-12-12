/*
 * Luz da colmeia (put-to-light): o aparelho só mostra. Pareia uma vez (modo de configuração), abre o fluxo de
 * eventos da API e desenha o mapa e o quadro nas fitas. Ver o PROTOCOLO.md.
 */
#include <string.h>

#include "armazenamento.h"
#include "atualizacao.h"
#include "driver/gpio.h"
#include "esp_bt.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_system.h"
#include "fita.h"
#include "fluxo.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "painel.h"
#include "pareamento.h"
#include "quadro.h"
#include "sdkconfig.h"
#include "wifi.h"

static const char *TAG = "colmeia";

/* Sobrevive ao esp_restart (não ao desligar): o botão pede o modo de configuração no próximo boot. */
#define PEDIDO_CONFIGURACAO 0xC01E1A00u
static RTC_NOINIT_ATTR uint32_t pedido_configuracao;

#define BOTAO_SEGURAR_MS 5000
#define BOTAO_TOQUE_MS 100

/* BOOT segurado 5 s (logo depois de ligar, ou a qualquer momento): modo de configuração. Toque curto: no modo de
 * configuração, a página seguinte da tela; fora dele, o modo seguinte das fitas (normal, demo, teste das cores).
 * Segurar o BOOT enquanto liga a placa a põe no modo de gravação do ROM: aperte depois de ligar.
 * arg: se a placa reiniciou pelo botão. O dedo ainda está nele, e esse resto de aperto não vale. */
static void tarefa_botao(void *arg)
{
    gpio_config_t config = {
        .pin_bit_mask = 1ULL << CONFIG_COLMEIA_GPIO_BOTAO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&config);
    while (arg != NULL && gpio_get_level(CONFIG_COLMEIA_GPIO_BOTAO) == 0) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    int segurado_ms = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(50));
        if (gpio_get_level(CONFIG_COLMEIA_GPIO_BOTAO) == 0) {
            segurado_ms += 50;
            if (segurado_ms >= BOTAO_SEGURAR_MS) {
                ESP_LOGW(TAG, "BOOT segurado: modo de configuração");
                pedido_configuracao = PEDIDO_CONFIGURACAO;
                esp_restart();
            }
        } else {
            if (segurado_ms >= BOTAO_TOQUE_MS) {
                if (!painel_pagina_proxima()) {
                    quadro_modo_proximo();
                }
            }
            segurado_ms = 0;
        }
    }
}

void app_main(void)
{
    static armazenamento_config_t config;
    bool forcar = pedido_configuracao == PEDIDO_CONFIGURACAO;
    pedido_configuracao = 0;

    ESP_ERROR_CHECK(armazenamento_iniciar());
    armazenamento_ler(&config);
    ESP_LOGI(TAG, "colmeia-luz %s (%d), placa %s", pareamento_versao_texto(), pareamento_versao_codigo(),
             CONFIG_COLMEIA_PLACA);

    painel_iniciar(&config);
    ESP_ERROR_CHECK(fita_iniciar());
    ESP_ERROR_CHECK(quadro_iniciar(painel_estado));
    painel_redesenhar(); /* só agora: o desenho lê o quadro, e a tarefa do painel tem prioridade maior que esta */
    atualizacao_iniciar();
    xTaskCreate(tarefa_botao, "botao", 2048, forcar ? &pedido_configuracao : NULL, 2, NULL);

    if (forcar || config.token[0] == '\0' || config.ssid[0] == '\0') {
        luz_cx_configuracao(quadro_travar());
        quadro_destravar();
        wifi_modo_configuracao(&config, painel_configuracao); /* não volta: grava e reinicia */
    }

    /* Fora do modo de configuração não há Bluetooth: devolve a memória dele. */
    esp_bt_mem_release(ESP_BT_MODE_BLE);
    wifi_conectar(config.ssid, config.senha_wifi);
    fluxo_resultado_t r = fluxo_executar(config.api, config.token);
    if (r == FLUXO_TOKEN_RECUSADO) {
        /* 401: desconectado no web ou token desconhecido. Volta ao modo de configuração. */
        ESP_LOGW(TAG, "token recusado: apagando e voltando ao modo de configuração");
        armazenamento_apagar_token();
    }
    esp_restart();
}
