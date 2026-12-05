#include "luz_dns.h"

#include <string.h>

#define CABECALHO 12

size_t luz_dns_responder(const uint8_t *consulta, size_t tamanho, const uint8_t ip[4], uint8_t *resposta,
                         size_t capacidade)
{
    /* Cabeçalho: id (2), opções (2), perguntas, respostas, autoridades, adicionais (2 cada). */
    if (tamanho < CABECALHO || (consulta[2] & 0x80) != 0 || (consulta[2] & 0x78) != 0) {
        return 0; /* curta demais, já é resposta, ou não é consulta comum */
    }
    if (consulta[4] != 0 || consulta[5] != 1) {
        return 0;
    }
    /* O nome: rótulos com o tamanho na frente, até o rótulo vazio. Ponteiro de compressão não vale na pergunta. */
    size_t p = CABECALHO;
    for (;;) {
        if (p >= tamanho) {
            return 0;
        }
        uint8_t n = consulta[p];
        if ((n & 0xC0) != 0) {
            return 0;
        }
        p += 1 + (size_t)n;
        if (n == 0) {
            break;
        }
    }
    if (p + 4 > tamanho) {
        return 0;
    }
    int tipo = (consulta[p] << 8) | consulta[p + 1], classe = (consulta[p + 2] << 8) | consulta[p + 3];
    size_t pergunta_fim = p + 4;
    int com_endereco = tipo == 1 && classe == 1;
    size_t total = pergunta_fim + (com_endereco ? 16 : 0);
    if (total > capacidade) {
        return 0;
    }

    memcpy(resposta, consulta, pergunta_fim);
    resposta[2] = (uint8_t)(0x84 | (consulta[2] & 0x01)); /* resposta, com autoridade, repete o "recursão pedida" */
    resposta[3] = 0x80;                                   /* recursão disponível, sem erro */
    resposta[6] = 0;
    resposta[7] = com_endereco ? 1 : 0;
    memset(&resposta[8], 0, 4);
    if (com_endereco) {
        static const uint8_t registro[12] = {
            0xC0, CABECALHO, /* o nome: ponteiro para o da pergunta */
            0, 1, 0, 1,      /* tipo A, classe IN */
            0, 0, 0, 60,     /* validade em segundos */
            0, 4,            /* 4 bytes de endereço */
        };
        memcpy(&resposta[pergunta_fim], registro, sizeof(registro));
        memcpy(&resposta[pergunta_fim + sizeof(registro)], ip, 4);
    }
    return total;
}
