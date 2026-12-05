#include "painel.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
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

#define REDESENHAR_MS 2000 /* o sinal do Wi-Fi e o "há quanto tempo" mudam sozinhos */

static const uint16_t cor_do_sinal[] = { TELA_VERDE, TELA_VERDE, TELA_AMBAR, TELA_VERMELHO };

static void desenhar(void)
{
    char versao[24], rede[48], modulo[64], api[48], mensagem[64], sinal[40], ip[32], evento[40], ha[16];
    wifi_configuracao_info_t info;
    int rssi = 0;

    xSemaphoreTake(trava, portMAX_DELAY);
    luz_cx_estado_t e = estado;
    info = info_configuracao;
    snprintf(mensagem, sizeof(mensagem), "%s", mensagem_configuracao);
    xSemaphoreGive(trava);

    snprintf(versao, sizeof(versao), "Versão %s", pareamento_versao_texto());
    snprintf(rede, sizeof(rede), "Wi-Fi: %s", config->ssid);
    quadro_modulo(modulo, sizeof(modulo));
    if (modulo[0] == '\0') {
        snprintf(modulo, sizeof(modulo), "%s", config->modulo);
    }
    /* Só o host da API, sem o https://, cortado na largura da linha da tela (41 caracteres depois de "API: "). */
    const char *host = strstr(config->api, "://");
    snprintf(api, sizeof(api), "API: %.41s", host != NULL ? host + 3 : config->api);

    /* O Wi-Fi do galpão: sinal e IP, ou que ainda não tem. */
    char ip_texto[16];
    bool tem_wifi = e != LUZ_CX_CONFIGURACAO && wifi_situacao(&rssi, ip_texto, sizeof(ip_texto));
    uint16_t cor_sinal = TELA_AMBAR;
    if (tem_wifi) {
        luz_painel_sinal(rssi, sinal, sizeof(sinal));
        cor_sinal = cor_do_sinal[luz_painel_qualidade(rssi)];
        snprintf(ip, sizeof(ip), "IP: %s", ip_texto);
    } else {
        snprintf(sinal, sizeof(sinal), "Wi-Fi sem conexão");
        snprintf(ip, sizeof(ip), "IP: -");
    }
    /* O link com a API: o último evento do fluxo (o batimento chega a cada poucos segundos). */
    int64_t ultimo = quadro_ultimo_evento_ms();
    if (ultimo == 0) {
        snprintf(evento, sizeof(evento), "API: nenhum evento ainda");
    } else {
        luz_painel_ha(quadro_agora_ms() - ultimo, ha, sizeof(ha));
        snprintf(evento, sizeof(evento), "Último evento: %s", ha);
    }

    tela_linha_t l[9];
    int n = 0;
    switch (e) {
    case LUZ_CX_CONFIGURACAO:
        l[n++] = (tela_linha_t) { "Configurar", 2, TELA_AZUL };
        l[n++] = (tela_linha_t) { "Rede Wi-Fi e senha:", 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { info.rede, 2, TELA_BRANCO };
        l[n++] = (tela_linha_t) { info.senha, 2, TELA_BRANCO };
        l[n++] = (tela_linha_t) { "Abra http://192.168.4.1", 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { mensagem[0] != '\0' ? mensagem : versao, 1,
                                  mensagem[0] != '\0' ? TELA_AMBAR : TELA_CINZA };
        break;
    case LUZ_CX_CONECTADO: /* 2 linhas grandes + 6 pequenas = 160 de 172 px */
        l[n++] = (tela_linha_t) { "Conectado", 2, TELA_VERDE };
        l[n++] = (tela_linha_t) { modulo, 2, TELA_BRANCO };
        l[n++] = (tela_linha_t) { evento, 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { rede, 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { sinal, 1, cor_sinal };
        l[n++] = (tela_linha_t) { ip, 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { api, 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { versao, 1, TELA_CINZA };
        break;
    case LUZ_CX_SEM_NOTICIA:
        l[n++] = (tela_linha_t) { "Sem conexão", 2, TELA_AMBAR };
        l[n++] = (tela_linha_t) { "Nichos apagados. Tentando...", 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { evento, 1, TELA_AMBAR };
        l[n++] = (tela_linha_t) { rede, 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { sinal, 1, cor_sinal };
        l[n++] = (tela_linha_t) { ip, 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { api, 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { versao, 1, TELA_CINZA };
        break;
    case LUZ_CX_ATUALIZANDO:
        l[n++] = (tela_linha_t) { "Atualizando", 2, TELA_CIANO };
        l[n++] = (tela_linha_t) { "Não desligue.", 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { versao, 1, TELA_CINZA };
        break;
    default:
        l[n++] = (tela_linha_t) { "Conectando", 2, TELA_AMBAR };
        l[n++] = (tela_linha_t) { modulo, 1, TELA_BRANCO };
        l[n++] = (tela_linha_t) { evento, 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { rede, 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { sinal, 1, cor_sinal };
        l[n++] = (tela_linha_t) { ip, 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { api, 1, TELA_CINZA };
        l[n++] = (tela_linha_t) { versao, 1, TELA_CINZA };
        break;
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

void painel_configuracao(const wifi_configuracao_info_t *info)
{
    xSemaphoreTake(trava, portMAX_DELAY);
    info_configuracao = *info;
    info_configuracao.mensagem = NULL;
    snprintf(mensagem_configuracao, sizeof(mensagem_configuracao), "%s", info->mensagem != NULL ? info->mensagem : "");
    estado = LUZ_CX_CONFIGURACAO;
    xSemaphoreGive(trava);
    xTaskNotifyGive(tarefa);
}
