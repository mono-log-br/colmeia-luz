#include "painel.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "luz_configurar.h"
#include "luz_painel.h"
#include "pareamento.h"
#include "quadro.h"
#include "tela.h"
#include "wifi.h"

static TaskHandle_t tarefa;
static SemaphoreHandle_t trava;
static const armazenamento_config_t *config;
static luz_cx_estado_t estado = LUZ_CX_CONECTANDO;
static wifi_configuracao_info_t info_configuracao;
static char mensagem_configuracao[64];

/* A página aberta (luz_painel.h), trocada pelo toque curto no BOOT, e desde quando. */
static luz_pagina_t pagina = LUZ_PAGINA_PRINCIPAL;
static int64_t pagina_desde_ms;

#define REDESENHAR_MS 2000 /* o sinal do Wi-Fi e o "há quanto tempo" mudam sozinhos */

static const uint16_t cor_do_sinal[] = { TELA_VERDE, TELA_VERDE, TELA_AMBAR, TELA_VERMELHO };

/* As fitas acompanham a página: a demo e o teste rodam enquanto a deles está aberta. Com a trava fechada. */
static void abrir_pagina(luz_pagina_t nova)
{
    pagina = nova;
    pagina_desde_ms = quadro_agora_ms();
    quadro_modo_definir(nova == LUZ_PAGINA_DEMO                                       ? QUADRO_MODO_DEMO
                        : nova == LUZ_PAGINA_TESTE || nova == LUZ_PAGINA_TESTE_CFG ? QUADRO_MODO_TESTE
                                                                                   : QUADRO_MODO_NORMAL);
}

static void desenhar(void)
{
    /* Cabem um título (34 px) e 5 linhas normais (26 px). Ao lado do símbolo (o título e as 2 primeiras linhas)
     * vão 17 letras normais ou 13 de título; abaixo dele, 25. O que passar quebra nas palavras e continua na linha
     * de baixo (tela_mostrar), empurrando as seguintes. */
    char nome[33], placa[40], qr[32], senha[24];
    char versao[24], modulo[64], api[48], mensagem[64], sinal[40], ip[32], evento[40], ha[16];
    wifi_configuracao_info_t info;
    int rssi = 0;

    xSemaphoreTake(trava, portMAX_DELAY);
    if (luz_painel_volta_sozinha(pagina, quadro_agora_ms() - pagina_desde_ms)) {
        abrir_pagina(LUZ_PAGINA_PRINCIPAL);
    }
    luz_cx_estado_t e = estado;
    info = info_configuracao;
    luz_pagina_t p = pagina;
    snprintf(mensagem, sizeof(mensagem), "%s", mensagem_configuracao);
    xSemaphoreGive(trava);

    wifi_nome_configuracao(nome, sizeof(nome));
    const char *traco = strrchr(nome, '-');
    snprintf(placa, sizeof(placa), "Placa %s", traco != NULL ? traco + 1 : nome);
    snprintf(versao, sizeof(versao), "Versão %s", pareamento_versao_texto());
    quadro_modulo(modulo, sizeof(modulo));
    if (modulo[0] == '\0') {
        bool pareado = config->token[0] != '\0' && config->modulo[0] != '\0';
        snprintf(modulo, sizeof(modulo), "%s", pareado ? config->modulo : "Sem módulo");
    }
    /* Só o host da API, sem o https://. */
    const char *host = strstr(config->api, "://");
    snprintf(api, sizeof(api), "%.47s", host != NULL ? host + 3 : config->api);

    /* O Wi-Fi do galpão: sinal e IP, ou que ainda não tem. */
    char ip_texto[16];
    bool tem_wifi = e != LUZ_CX_CONFIGURACAO && wifi_situacao(&rssi, ip_texto, sizeof(ip_texto));

    tela_linha_t l[9];
    int n = 0;
    if (e == LUZ_CX_ATUALIZANDO) {
        l[n++] = (tela_linha_t) { "Atualizando", 2, TELA_CIANO };
        l[n++] = (tela_linha_t) { "Não desligue", 2, TELA_BRANCO };
        tela_mostrar_pe(l, n, 1);
        return;
    }
    if (mensagem[0] != '\0') {
        /* Já recebeu a configuração, pela página ou pelo Bluetooth: só o andamento. */
        l[n++] = (tela_linha_t) { "Configurando", 2, TELA_AZUL };
        l[n++] = (tela_linha_t) { mensagem, 1, TELA_BRANCO };
        tela_mostrar(l, n);
        return;
    }
    switch (p) {
    case LUZ_PAGINA_QR:
        l[n++] = (tela_linha_t) { "Leia o QR", 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { "no coletor", 1, TELA_BRANCO };
        luz_cfg_qr(info.rede, info.senha, qr, sizeof(qr));
        tela_mostrar_qr(l, n, qr);
        return;
    case LUZ_PAGINA_CELULAR:
        snprintf(senha, sizeof(senha), "Senha: %s", info.senha);
        l[n++] = (tela_linha_t) { "Pelo celular", 2, TELA_AZUL };
        l[n++] = (tela_linha_t) { "Entre no Wi-Fi", 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { info.rede, 1, TELA_AMBAR };
        l[n++] = (tela_linha_t) { senha, 1, TELA_AMBAR };
        l[n++] = (tela_linha_t) { "Abra 192.168.4.1", 1, TELA_BRANCO };
        break;
    case LUZ_PAGINA_APARELHO_CFG:
        l[n++] = (tela_linha_t) { "Aparelho", 2, TELA_AZUL };
        l[n++] = (tela_linha_t) { placa, 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { versao, 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { modulo, 1, TELA_AMBAR };
        l[n++] = (tela_linha_t) { config->ssid[0] != '\0' ? config->ssid : "Sem Wi-Fi gravado", 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { api, 1, TELA_CINZA };
        break;
    case LUZ_PAGINA_REDE: {
        uint16_t cor_sinal = TELA_AMBAR;
        if (tem_wifi) {
            luz_painel_sinal(rssi, sinal, sizeof(sinal));
            cor_sinal = cor_do_sinal[luz_painel_qualidade(rssi)];
            snprintf(ip, sizeof(ip), "IP %s", ip_texto);
        } else {
            snprintf(sinal, sizeof(sinal), "Sem Wi-Fi");
            snprintf(ip, sizeof(ip), "Sem IP");
        }
        /* O link com a API: o último evento do fluxo (o batimento chega a cada poucos segundos). */
        int64_t ultimo = quadro_ultimo_evento_ms();
        if (ultimo == 0) {
            snprintf(evento, sizeof(evento), "Servidor: sem resposta");
        } else {
            luz_painel_ha(quadro_agora_ms() - ultimo, ha, sizeof(ha));
            snprintf(evento, sizeof(evento), "Servidor: %s", ha);
        }
        l[n++] = (tela_linha_t) { "Rede", 2, TELA_AZUL };
        l[n++] = (tela_linha_t) { config->ssid, 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { sinal, 1, cor_sinal };
        l[n++] = (tela_linha_t) { ip, 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { evento, 1, TELA_BRANCO };
        break;
    }
    case LUZ_PAGINA_APARELHO:
        l[n++] = (tela_linha_t) { "Aparelho", 2, TELA_AZUL };
        l[n++] = (tela_linha_t) { placa, 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { versao, 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { modulo, 1, TELA_AMBAR };
        break;
    case LUZ_PAGINA_DEMO:
        l[n++] = (tela_linha_t) { "Demo", 2, TELA_AZUL };
        l[n++] = (tela_linha_t) { "Como o logo do DVD: vai bater no canto?", 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { "Os pedidos não acendem.", 1, TELA_AMBAR };
        break;
    case LUZ_PAGINA_TESTE:
    case LUZ_PAGINA_TESTE_CFG:
        l[n++] = (tela_linha_t) { "Testar fitas", 2, TELA_AZUL };
        l[n++] = (tela_linha_t) { "Todos os LEDs em vermelho, verde e azul.", 1, TELA_BRANCO };
        if (p == LUZ_PAGINA_TESTE) {
            l[n++] = (tela_linha_t) { "Os pedidos não acendem.", 1, TELA_AMBAR };
        }
        break;
    default:
        /* A principal: se está funcionando (e o que falta, quando não está), em que servidor e em que módulo. */
        if (e == LUZ_CX_CONECTADO) {
            l[n++] = (tela_linha_t) { "Conectado", 2, TELA_VERDE };
        } else if (e == LUZ_CX_CONFIGURACAO) {
            l[n++] = (tela_linha_t) { "Configuração", 2, TELA_AZUL }; /* só até a rede e o Bluetooth abrirem */
        } else if (e == LUZ_CX_SEM_NOTICIA) {
            l[n++] = (tela_linha_t) { "Sem conexão", 2, TELA_AMBAR };
            l[n++] = (tela_linha_t) { tem_wifi ? "com o servidor" : "com o Wi-Fi", 1, TELA_BRANCO };
        } else {
            l[n++] = (tela_linha_t) { "Conectando", 2, TELA_AMBAR };
            l[n++] = (tela_linha_t) { tem_wifi ? "no servidor" : "no Wi-Fi", 1, TELA_BRANCO };
        }
        l[n++] = (tela_linha_t) { api, 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { modulo, 2, TELA_BRANCO };
        tela_mostrar_pe(l, n, 1);
        return;
    }
    tela_mostrar(l, n);
}

static void tarefa_painel(void *arg)
{
    /* O primeiro desenho espera o painel_redesenhar(): antes dele o quadro não existe. Depois, redesenha a cada
     * mudança de estado ou a cada REDESENHAR_MS. */
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    for (;;) {
        desenhar();
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(REDESENHAR_MS));
    }
}

void painel_iniciar(const armazenamento_config_t *configuracao)
{
    config = configuracao;
    trava = xSemaphoreCreateMutex();
    if (tela_iniciar() != ESP_OK) {
        ESP_LOGW("painel", "tela não iniciou: segue sem ela");
    }
    xTaskCreate(tarefa_painel, "painel", 4096, NULL, 3, &tarefa);
}

void painel_redesenhar(void)
{
    xTaskNotifyGive(tarefa);
}

void painel_estado(luz_cx_estado_t novo)
{
    xSemaphoreTake(trava, portMAX_DELAY);
    estado = novo;
    xSemaphoreGive(trava);
    xTaskNotifyGive(tarefa);
}

void painel_pagina_proxima(void)
{
    bool tem_mapa = quadro_tem_mapa();
    xSemaphoreTake(trava, portMAX_DELAY);
    if (mensagem_configuracao[0] == '\0' && estado != LUZ_CX_ATUALIZANDO) {
        abrir_pagina(luz_painel_proxima(pagina, info_configuracao.bluetooth, tem_mapa));
    }
    xSemaphoreGive(trava);
    xTaskNotifyGive(tarefa);
}

void painel_configuracao(const wifi_configuracao_info_t *info)
{
    xSemaphoreTake(trava, portMAX_DELAY);
    /* Entrou no modo de configuração, ou começou a configurar (o teste das fitas para, e um erro volta à primeira). */
    if (info->mensagem != NULL || pagina >= LUZ_PAGINA_PRINCIPAL || (pagina == LUZ_PAGINA_QR && !info->bluetooth)) {
        abrir_pagina(luz_painel_primeira(true, info->bluetooth));
    }
    info_configuracao = *info;
    info_configuracao.mensagem = NULL;
    snprintf(mensagem_configuracao, sizeof(mensagem_configuracao), "%s", info->mensagem != NULL ? info->mensagem : "");
    estado = LUZ_CX_CONFIGURACAO;
    xSemaphoreGive(trava);
    xTaskNotifyGive(tarefa);
}
