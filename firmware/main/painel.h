/* O que a tela da placa mostra em cada estado. */
#pragma once

#include <stdbool.h>

#include "armazenamento.h"
#include "luz_conexao.h"
#include "wifi.h"

/* Liga a tela e cria a tarefa do painel, sem desenhar: o desenho lê o quadro (o módulo do mapa), que ainda não
 * existe. Chame painel_redesenhar() depois de quadro_iniciar(). */
void painel_iniciar(const armazenamento_config_t *config);
void painel_redesenhar(void);
void painel_estado(luz_cx_estado_t estado);
void painel_configuracao(const wifi_configuracao_info_t *info);

/* No modo de configuração, passa à página seguinte (QR, celular, aparelho, teste das fitas) e devolve true. Fora dele
 * não faz nada e devolve false. */
bool painel_pagina_proxima(void);
