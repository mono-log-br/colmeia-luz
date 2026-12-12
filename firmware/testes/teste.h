/* Um mínimo de testes: sem dependência nenhuma. */
#pragma once

#include <stdio.h>
#include <string.h>

extern int teste_falhas;
extern int teste_conferencias;

#define CONFERIR(cond)                                                                    \
    do {                                                                                  \
        teste_conferencias++;                                                             \
        if (!(cond)) {                                                                    \
            teste_falhas++;                                                               \
            fprintf(stderr, "  FALHOU %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
        }                                                                                 \
    } while (0)

#define CONFERIR_INT(esperado, obtido)                                                    \
    do {                                                                                  \
        long long e_ = (long long)(esperado), o_ = (long long)(obtido);                  \
        teste_conferencias++;                                                             \
        if (e_ != o_) {                                                                   \
            teste_falhas++;                                                               \
            fprintf(stderr, "  FALHOU %s:%d: %s: esperado %lld, veio %lld\n", __FILE__,  \
                    __LINE__, #obtido, e_, o_);                                           \
        }                                                                                 \
    } while (0)

#define CONFERIR_TEXTO(esperado, obtido)                                                  \
    do {                                                                                  \
        const char *e_ = (esperado), *o_ = (obtido);                                      \
        teste_conferencias++;                                                             \
        if (o_ == NULL || strcmp(e_, o_) != 0) {                                          \
            teste_falhas++;                                                               \
            fprintf(stderr, "  FALHOU %s:%d: %s: esperado \"%s\", veio \"%s\"\n",         \
                    __FILE__, __LINE__, #obtido, e_, o_ ? o_ : "(null)");                 \
        }                                                                                 \
    } while (0)

#define TESTE(nome) static void nome(void)
#define RODAR(nome)                                                                       \
    do {                                                                                  \
        int antes_ = teste_falhas;                                                        \
        nome();                                                                           \
        printf("%s %s\n", teste_falhas == antes_ ? "ok    " : "FALHOU", #nome);           \
    } while (0)

void testes_versao(void);
void testes_sse(void);
void testes_mapa(void);
void testes_desenho(void);
void testes_conexao(void);
void testes_atualizacao(void);
void testes_pareamento(void);
void testes_painel(void);
void testes_dns(void);
void testes_demo(void);
void testes_configurar(void);
