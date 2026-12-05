/*
 * Versão do firmware: o texto "maior.menor.correção" e o código inteiro do protocolo
 * (maior*10000 + menor*100 + correção; "0.1.0" = 100).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Código da versão a partir do texto. Aceita um sufixo depois de '-' ou '+' ("0.1.0-dev"), que não conta.
 * Devolve -1 se o texto não for uma versão (menor e correção vão de 0 a 99). */
int luz_versao_codigo(const char *texto);

/* O texto a partir do código ("0.1.0"). Devolve false se não couber ou o código for negativo. */
bool luz_versao_texto(int codigo, char *saida, size_t capacidade);

#ifdef __cplusplus
}
#endif
