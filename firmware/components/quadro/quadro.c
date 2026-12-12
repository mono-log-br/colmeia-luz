#include "quadro.h"

#include <stdio.h>
#include <string.h>

#include "armazenamento.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "fita.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "luz_demo.h"
#include "luz_desenho.h"
#include "sdkconfig.h"
#include "tela.h"

static const char *TAG = "quadro";

#define PERIODO_MS 20 /* ~50 Hz */
#define LEDS_MAX CONFIG_COLMEIA_LEDS_MAX_SAIDA

static SemaphoreHandle_t trava;
static luz_conexao_t conexao;

/* Dois de cada: lê no reserva sem segurar a trava durante o JSON e troca. */
static luz_mapa_t mapas[2];
static luz_quadro_t quadros[2];
static luz_mapa_t *mapa = &mapas[0];
static luz_quadro_t *quadro = &quadros[0];
static bool tem_mapa;
static bool tem_quadro;
static SemaphoreHandle_t trava_leitura; /* uma leitura de cada vez usa os reservas */

static uint8_t pixels[FITA_SAIDAS][LEDS_MAX * 3];
static uint16_t leds_enviar[FITA_SAIDAS] = { LEDS_MAX, LEDS_MAX };
static uint16_t fita_cima; /* do último mapa, guardada na NVS: a maré do conectando já sai certa no boot */
static quadro_ao_mudar_t ao_mudar;
static quadro_modo_t modo;     /* a demo ou o teste das fitas no lugar do quadro */
static int64_t modo_inicio_ms;
static luz_quadro_t quadro_demo;

static const luz_limites_t limites_firmware = {
    .brilho = CONFIG_COLMEIA_BRILHO_MAX,
    .corrente_ma = CONFIG_COLMEIA_CORRENTE_MAX_MA,
    .ma_por_canal = CONFIG_COLMEIA_MA_POR_CANAL,
};

int64_t quadro_agora_ms(void)
{
    return esp_timer_get_time() / 1000;
}

luz_conexao_t *quadro_travar(void)
{
    xSemaphoreTake(trava, portMAX_DELAY);
    return &conexao;
}

void quadro_destravar(void)
{
    xSemaphoreGive(trava);
}

int quadro_receber_mapa(const char *json, size_t tamanho)
{
    xSemaphoreTake(trava_leitura, portMAX_DELAY);
    luz_mapa_t *novo = (mapa == &mapas[0]) ? &mapas[1] : &mapas[0];
    int r = luz_mapa_ler(json, tamanho, novo);
    if (r == LUZ_OK) {
        for (int s = 0; s < novo->n_saidas; s++) {
            if (novo->saidas[s].leds > LEDS_MAX) {
                ESP_LOGW(TAG, "saída %c com %u LEDs: o firmware vai até %d", novo->saidas[s].lado,
                         novo->saidas[s].leds, LEDS_MAX);
            }
        }
        uint16_t cima = luz_fita_cima(novo);
        xSemaphoreTake(trava, portMAX_DELAY);
        bool cima_mudou = cima != fita_cima;
        fita_cima = cima;
        mapa = novo;
        tem_mapa = true;
        tem_quadro = false; /* o quadro velho aponta para o mapa velho */
        quadro->n_acesos = 0;
        luz_cx_mapa(&conexao, quadro_agora_ms());
        /* Quantos LEDs mandar: os do mapa; uma saída que o mapa não tem fica com o máximo (apagada). */
        for (int s = 0; s < FITA_SAIDAS; s++) {
            uint16_t n = s < mapa->n_saidas ? mapa->saidas[s].leds : LEDS_MAX;
            leds_enviar[s] = n > LEDS_MAX ? LEDS_MAX : n;
        }
        xSemaphoreGive(trava);
        ESP_LOGI(TAG, "mapa: %s, %d nichos, %d saídas, %d trechos ignorados, fita de cima com %u LEDs",
                 novo->modulo, novo->n_nichos, novo->n_saidas, novo->trechos_ignorados, cima);
        if (cima_mudou && armazenamento_gravar_fita_cima(cima) != ESP_OK) {
            ESP_LOGW(TAG, "não guardou a fita de cima");
        }
    } else {
        ESP_LOGW(TAG, "mapa inválido (%d)", r);
    }
    xSemaphoreGive(trava_leitura);
    return r;
}

int quadro_receber_quadro(const char *json, size_t tamanho, int *acesos)
{
    *acesos = 0;
    xSemaphoreTake(trava_leitura, portMAX_DELAY);
    if (!tem_mapa) {
        xSemaphoreGive(trava_leitura);
        return LUZ_ERRO_CAMPO;
    }
    luz_quadro_t *novo = (quadro == &quadros[0]) ? &quadros[1] : &quadros[0];
    /* O mapa só muda com trava_leitura, que esta função segura: dá para ler sem a trava do desenho. */
    int r = luz_quadro_ler(json, tamanho, mapa, novo);
    xSemaphoreTake(trava, portMAX_DELAY);
    if (r == LUZ_OK) {
        quadro = novo;
        tem_quadro = true;
        *acesos = novo->n_acesos;
    } else {
        tem_quadro = false; /* quadro ilegível: apaga (luz velha é pior que apagada) */
    }
    xSemaphoreGive(trava);
    if (r == LUZ_OK) {
        ESP_LOGD(TAG, "quadro %ld: %d acesos, %d ignorados", novo->seq, novo->n_acesos, novo->ignorados);
    } else {
        ESP_LOGW(TAG, "quadro inválido (%d)", r);
    }
    xSemaphoreGive(trava_leitura);
    return r;
}

void quadro_esquecer(void)
{
    xSemaphoreTake(trava, portMAX_DELAY);
    tem_mapa = false;
    tem_quadro = false;
    xSemaphoreGive(trava);
}

bool quadro_versao_publicada(luz_versao_publicada_t *versao)
{
    xSemaphoreTake(trava, portMAX_DELAY);
    bool ok = tem_mapa;
    if (ok) {
        *versao = mapa->versao;
    }
    xSemaphoreGive(trava);
    return ok;
}

int64_t quadro_ultimo_evento_ms(void)
{
    xSemaphoreTake(trava, portMAX_DELAY);
    int64_t ms = conexao.ultimo_evento_ms;
    xSemaphoreGive(trava);
    return ms;
}

void quadro_modulo(char *saida, size_t capacidade)
{
    xSemaphoreTake(trava, portMAX_DELAY);
    snprintf(saida, capacidade, "%s", tem_mapa ? mapa->modulo : "");
    xSemaphoreGive(trava);
}

bool quadro_tem_mapa(void)
{
    xSemaphoreTake(trava, portMAX_DELAY);
    bool tem = tem_mapa;
    xSemaphoreGive(trava);
    return tem;
}

void quadro_modo_definir(quadro_modo_t novo)
{
    static const char *const nomes[] = { "normal", "demo", "teste das fitas (vermelho, verde, azul)" };
    xSemaphoreTake(trava, portMAX_DELAY);
    bool mudou = modo != novo;
    if (mudou) {
        modo = novo;
        modo_inicio_ms = quadro_agora_ms();
    }
    xSemaphoreGive(trava);
    if (mudou) {
        ESP_LOGI(TAG, "modo: %s", nomes[novo]);
    }
}

static void tarefa_desenho(void *arg)
{
    luz_cx_estado_t estado_anterior = (luz_cx_estado_t)-1;
    bool testava = false;
    TickType_t proximo = xTaskGetTickCount();
    for (;;) {
        int64_t agora = quadro_agora_ms();
        luz_buffer_t buffers[FITA_SAIDAS];

        xSemaphoreTake(trava, portMAX_DELAY);
        /* O cão de guarda também aqui: apaga na hora, mesmo que a tarefa do fluxo esteja presa numa leitura. */
        bool pode = luz_cx_pode_acender(&conexao, agora) && !luz_cx_vencido(&conexao, agora) && tem_mapa;
        luz_sinal_t sinal = luz_cx_sinal(&conexao, agora);
        if (luz_cx_vencido(&conexao, agora)) {
            sinal = LUZ_SINAL_CONECTANDO;
        }
        luz_limites_t limites = luz_limites_efetivos(tem_mapa ? &mapa->limites : NULL, &limites_firmware);
        /* O teste vai até o máximo do firmware, não até o mapa, para pegar também o LED que o mapa não conta. O
         * primeiro quadro depois dele também: o WS2812 guarda a cor, e a sobra ficaria acesa. */
        bool testa = modo == QUADRO_MODO_TESTE;
        for (int s = 0; s < FITA_SAIDAS; s++) {
            buffers[s].rgb = pixels[s];
            buffers[s].leds = testa || testava ? LEDS_MAX : leds_enviar[s];
            buffers[s].fita_cima = s == 0 ? fita_cima : 0;
        }
        testava = testa;
        if (testa) {
            luz_teste_desenhar(agora - modo_inicio_ms, &limites, buffers, FITA_SAIDAS);
        } else if (modo == QUADRO_MODO_DEMO && tem_mapa) {
            /* A demo não depende da conexão: só do último mapa. Tetos de brilho e corrente valem igual. */
            luz_demo_quadro(mapa, agora - modo_inicio_ms, &quadro_demo);
            luz_desenhar(mapa, &quadro_demo, LUZ_SINAL_APAGADO, agora, &limites, buffers, FITA_SAIDAS);
        } else {
            luz_desenhar(pode ? mapa : NULL, (pode && tem_quadro) ? quadro : NULL, sinal, agora, &limites, buffers,
                         FITA_SAIDAS);
        }
        luz_cx_estado_t estado = conexao.estado;
        xSemaphoreGive(trava);

        const uint8_t *rgb[FITA_SAIDAS] = { pixels[0], pixels[1] };
        uint16_t leds[FITA_SAIDAS] = { buffers[0].leds, buffers[1].leds };
        fita_enviar(rgb, leds);

        if (estado != estado_anterior) {
            ESP_LOGI(TAG, "estado: %s", luz_cx_nome(estado));
            estado_anterior = estado;
            if (ao_mudar != NULL) {
                ao_mudar(estado);
            }
        }
        vTaskDelayUntil(&proximo, pdMS_TO_TICKS(PERIODO_MS));
    }
}

esp_err_t quadro_iniciar(quadro_ao_mudar_t ao_mudar_estado)
{
    trava = xSemaphoreCreateMutex();
    trava_leitura = xSemaphoreCreateMutex();
    if (trava == NULL || trava_leitura == NULL) {
        return ESP_ERR_NO_MEM;
    }
    ao_mudar = ao_mudar_estado;
    /* O LED RGB da placa fica apagado: o estado vai na tela. Apaga já no boot porque o WS2812 guarda a última cor
     * enquanto tiver energia, inclusive depois de um reset ou de uma gravação. */
    led_placa_cor(0, 0, 0);
    luz_cx_iniciar(&conexao);
    fita_cima = armazenamento_fita_cima();
    BaseType_t ok = xTaskCreate(tarefa_desenho, "desenho", 4096, NULL, 10, NULL);
    return ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
