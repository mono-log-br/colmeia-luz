/* O que a página e o Bluetooth dividem no modo de configuração. Só do componente. */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "armazenamento.h"
#include "luz_configurar.h"

/* Começa a trabalhar no pedido (conectar, parear, gravar e reiniciar). ssid vazio = o Wi-Fi gravado; api vazia = a
 * gravada. NULL se começou (ou se já estava trabalhando), senão o que está errado. */
const char *configuracao_pedir(const char *ssid, const char *senha, const char *api, const char *codigo);

/* "parado", "trabalhando", "erro" ou "pronto", e a mensagem. */
const char *configuracao_estado(char *mensagem, size_t capacidade);

const armazenamento_config_t *configuracao_atual(void);

/* As redes da última busca; buscando diz se há uma em andamento. de_novo pede outra, sem esperar. */
int configuracao_redes(luz_cfg_rede_t *saida, int max, bool de_novo, bool *buscando);

/* Liga o Bluetooth com o nome e a senha da rede de configuração. */
esp_err_t bluetooth_iniciar(const char *nome, const char *senha);
