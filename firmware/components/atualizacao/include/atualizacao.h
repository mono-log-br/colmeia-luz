/*
 * Atualização pela rede: duas partições, esp_https_ota, conferência do sha256 do mapa e da assinatura da imagem
 * (esta pelo próprio IDF em produção), e a volta à anterior: a imagem nova só vira válida depois de receber um
 * mapa; sem isso no prazo (Kconfig, 5 min), marca inválida e reinicia na anterior.
 */
#pragma once

#include "esp_err.h"
#include "luz_mapa.h"

/* Se a imagem que está rodando é nova (esperando conferência), liga o prazo da volta. */
void atualizacao_iniciar(void);

/* Recebeu um mapa: a imagem vale. */
void atualizacao_mapa_recebido(void);

/* Baixa e grava na outra partição. ESP_OK: é só reiniciar. */
esp_err_t atualizacao_executar(const char *api, const luz_versao_publicada_t *versao);
