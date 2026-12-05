/*
 * O pareamento com a API: troca o código de 15 minutos pelo token (POST /api/AparelhoLuz/pareamento).
 */
#pragma once

#include <stddef.h>

#include "esp_err.h"
#include "luz_pareamento.h"

/* ESP_OK com a resposta; senão a mensagem para a página (o "detail" do ProblemDetails, ou um texto pelo erro). */
esp_err_t pareamento_executar(const char *api, const char *codigo, luz_pareamento_resposta_t *resposta,
                              char *mensagem, size_t capacidade);

/* A versão deste firmware: o texto e o código (0.1.0 = 100). */
const char *pareamento_versao_texto(void);
int pareamento_versao_codigo(void);
