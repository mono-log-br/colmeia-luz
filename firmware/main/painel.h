/* O que a tela da placa mostra em cada estado. */
#pragma once

#include "armazenamento.h"
#include "luz_conexao.h"
#include "wifi.h"

void painel_iniciar(const armazenamento_config_t *config);
void painel_estado(luz_cx_estado_t estado);
void painel_configuracao(const wifi_configuracao_info_t *info);
