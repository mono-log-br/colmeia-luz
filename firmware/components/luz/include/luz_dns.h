/*
 * O DNS do modo de configuração (portal cativo): toda consulta de endereço recebe o IP do aparelho, para o celular
 * abrir a página de configuração sozinho ao entrar na rede. Só monta a resposta; o soquete é do componente wifi.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Monta a resposta a uma consulta DNS: repete a pergunta e, se ela pede um endereço IPv4 (tipo A, classe IN),
 * responde com o ip, com validade de 60 s; para outros tipos (AAAA, HTTPS...), resposta sem registro e sem erro.
 * Devolve o tamanho da resposta, ou 0 quando não responde: não é consulta, não tem exatamente uma pergunta, está
 * cortada ou não cabe. */
size_t luz_dns_responder(const uint8_t *consulta, size_t tamanho, const uint8_t ip[4], uint8_t *resposta,
                         size_t capacidade);

#ifdef __cplusplus
}
#endif
