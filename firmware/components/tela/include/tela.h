/*
 * A tela da placa (ST7789 pelo esp_lcd) e o LED RGB da placa. A tela mostra linhas de texto; quem decide o que
 * escrever é o main (painel.c).
 */
#pragma once

#include <stdint.h>

#include "esp_err.h"

/* Cores RGB565. */
#define TELA_BRANCO 0xFFFF
#define TELA_CINZA 0x8410
#define TELA_AZUL 0x3B9F
#define TELA_AMBAR 0xFC60
#define TELA_VERDE 0x2E6A
#define TELA_VERMELHO 0xD000
#define TELA_CIANO 0x07FF

typedef struct {
    const char *texto;  /* UTF-8; o que passar da largura quebra nas palavras e continua embaixo */
    uint8_t escala;     /* 1 (normal, 12x24) ou 2 (título, 16x32) */
    uint16_t cor;
} tela_linha_t;

esp_err_t tela_iniciar(void);

/* Desenha as linhas de cima para baixo e limpa o resto. Sem tela (Kconfig), não faz nada. */
void tela_mostrar(const tela_linha_t *linhas, int n);

/* O mesmo, com as últimas pe linhas no pé da tela, embaixo do símbolo. */
void tela_mostrar_pe(const tela_linha_t *linhas, int n, int pe);

/* Um QR à esquerda e as linhas embaixo do símbolo, rente ao pé do QR e à direita (2 de 11 letras), em preto no fundo branco: a cor da linha não vale. Só para texto curto (QR versão 1: até 20 letras maiúsculas e
 * números); o que não couber sai sem QR. */
void tela_mostrar_qr(const tela_linha_t *linhas, int n, const char *qr);

/* O LED RGB da placa (WS2812 num GPIO só, escrito bit a bit: os dois canais RMT do C6 são das fitas). */
void led_placa_cor(uint8_t r, uint8_t g, uint8_t b);
