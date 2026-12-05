#include "luz_dns.h"
#include "teste.h"

static const uint8_t ip[4] = { 192, 168, 4, 1 };

/* Consulta de "ab.c": id 0x1234, recursão pedida, 1 pergunta; faltam o tipo e a classe (4 bytes). */
#define NOME_AB_C 0x12, 0x34, 0x01, 0x00, 0, 1, 0, 0, 0, 0, 0, 0, 2, 'a', 'b', 1, 'c', 0

TESTE(endereco_ipv4_recebe_o_ip_do_aparelho)
{
    const uint8_t consulta[] = { NOME_AB_C, 0, 1, 0, 1 };
    uint8_t r[64];
    size_t n = luz_dns_responder(consulta, sizeof(consulta), ip, r, sizeof(r));
    CONFERIR_INT(sizeof(consulta) + 16, n);
    CONFERIR_INT(0x12, r[0]);
    CONFERIR_INT(0x34, r[1]);
    CONFERIR_INT(0x85, r[2]); /* resposta, autoridade, recursão pedida */
    CONFERIR_INT(0x80, r[3]);
    CONFERIR_INT(1, r[5]);    /* 1 pergunta */
    CONFERIR_INT(1, r[7]);    /* 1 resposta */
    CONFERIR(memcmp(&r[12], &consulta[12], sizeof(consulta) - 12) == 0); /* a pergunta volta igual */
    const uint8_t *reg = &r[sizeof(consulta)];
    CONFERIR_INT(0xC0, reg[0]);
    CONFERIR_INT(12, reg[1]);
    CONFERIR_INT(1, reg[3]);  /* tipo A */
    CONFERIR_INT(60, reg[9]); /* validade */
    CONFERIR_INT(4, reg[11]);
    CONFERIR(memcmp(&reg[12], ip, 4) == 0);
}

TESTE(outro_tipo_recebe_resposta_vazia)
{
    const uint8_t consulta[] = { NOME_AB_C, 0, 28, 0, 1 }; /* AAAA */
    uint8_t r[64];
    size_t n = luz_dns_responder(consulta, sizeof(consulta), ip, r, sizeof(r));
    CONFERIR_INT(sizeof(consulta), n);
    CONFERIR_INT(0, r[7]);
    CONFERIR_INT(0x80, r[3]); /* sem erro */
}

TESTE(o_que_nao_e_consulta_fica_sem_resposta)
{
    uint8_t r[64];
    const uint8_t resposta[] = { 0x12, 0x34, 0x81, 0x00, 0, 1, 0, 0, 0, 0, 0, 0, 2, 'a', 'b', 1, 'c', 0, 0, 1, 0, 1 };
    CONFERIR_INT(0, luz_dns_responder(resposta, sizeof(resposta), ip, r, sizeof(r)));
    const uint8_t duas[] = { 0x12, 0x34, 0x01, 0x00, 0, 2, 0, 0, 0, 0, 0, 0, 2, 'a', 'b', 1, 'c', 0, 0, 1, 0, 1 };
    CONFERIR_INT(0, luz_dns_responder(duas, sizeof(duas), ip, r, sizeof(r)));
    const uint8_t consulta[] = { NOME_AB_C, 0, 1, 0, 1 };
    CONFERIR_INT(0, luz_dns_responder(consulta, 5, ip, r, sizeof(r)));                    /* cabeçalho cortado */
    CONFERIR_INT(0, luz_dns_responder(consulta, sizeof(consulta) - 1, ip, r, sizeof(r))); /* pergunta cortada */
    CONFERIR_INT(0, luz_dns_responder(consulta, 15, ip, r, sizeof(r)));                   /* nome cortado */
    CONFERIR_INT(0, luz_dns_responder(consulta, sizeof(consulta), ip, r, sizeof(consulta) + 15)); /* não cabe */
    const uint8_t ponteiro[] = { 0x12, 0x34, 0x01, 0x00, 0, 1, 0, 0, 0, 0, 0, 0, 0xC0, 12, 0, 1, 0, 1 };
    CONFERIR_INT(0, luz_dns_responder(ponteiro, sizeof(ponteiro), ip, r, sizeof(r)));
}

void testes_dns(void)
{
    RODAR(endereco_ipv4_recebe_o_ip_do_aparelho);
    RODAR(outro_tipo_recebe_resposta_vazia);
    RODAR(o_que_nao_e_consulta_fica_sem_resposta);
}
