#!/usr/bin/env python3
"""Gera firmware/components/tela/fonte.c a partir dos BDF da Terminus (negrito, 12x24 e 16x32).

    python scripts/gerar-fonte.py caminho/ter-u24b.bdf caminho/ter-u32b.bdf

Os BDF vêm do terminus-font (https://terminus-font.sourceforge.net, SIL OFL 1.1; a licença fica em
firmware/components/tela/OFL-terminus.txt). Só entram os glifos que a tela usa: ASCII 32 a 126 e Latin-1 U+00C0 a
U+00FF (os acentos do português).
"""
import sys

CODIGOS = list(range(32, 127)) + list(range(0xC0, 0x100))


def ler_bdf(caminho):
    """Devolve (largura, altura, descida, {código: [linhas como inteiros, bit mais alto à esquerda]})."""
    glifos = {}
    largura = altura = descida = None
    with open(caminho, encoding='latin-1') as f:
        linhas = iter(f.read().splitlines())
    for linha in linhas:
        if linha.startswith('FONTBOUNDINGBOX'):
            _, w, h, _, y = linha.split()
            largura, altura, descida = int(w), int(h), int(y)
        elif linha.startswith('ENCODING'):
            codigo = int(linha.split()[1])
            caixa = None
            for linha in linhas:
                if linha.startswith('BBX'):
                    caixa = [int(v) for v in linha.split()[1:]]
                elif linha == 'BITMAP':
                    break
            w, h, x0, y0 = caixa
            bytes_linha = (w + 7) // 8
            cel = [0] * altura
            topo = altura - (y0 - descida) - h  # linha da célula onde começa o bitmap
            for i in range(h):
                v = int(next(linhas), 16) >> (bytes_linha * 8 - w)  # alinhado à direita, w bits
                cel[topo + i] = v << (largura - w - x0)
            glifos[codigo] = cel
    return largura, altura, descida, glifos


def tabela(nome, largura, glifos, bytes_linha):
    saida = [f'static const uint8_t {nome}[][{len(glifos[63]) * bytes_linha}] = {{']
    for c in CODIGOS:
        cel = glifos.get(c, glifos[63])
        bs = []
        for v in cel:
            v <<= bytes_linha * 8 - largura  # o pixel da esquerda no bit mais alto
            bs += [(v >> (8 * (bytes_linha - 1 - k))) & 0xFF for k in range(bytes_linha)]
        saida.append(f'    /* U+{c:04X} */ {{' + ', '.join(f'0x{b:02X}' for b in bs) + '},')
    saida.append('};')
    return '\n'.join(saida)


def main():
    l1, a1, _, g1 = ler_bdf(sys.argv[1])
    l2, a2, _, g2 = ler_bdf(sys.argv[2])
    assert (l1, a1, l2, a2) == (12, 24, 16, 32), (l1, a1, l2, a2)
    texto = f'''/*
 * Fontes bitmap da tela: a Terminus em negrito, 12x24 (linhas normais) e 16x32 (títulos), desenhadas pixel a pixel
 * nos dois tamanhos (a grande não é a normal ampliada). Copyright (C) 2020 Dimitar Toshkov Zhekov, SIL Open
 * Font License 1.1 (OFL-terminus.txt, nesta pasta). Glifos: ASCII 32 a 126 e Latin-1 U+00C0 a U+00FF. Uma linha por
 * 2 bytes, o mais alto primeiro, o bit mais alto à esquerda (na de 12, os 4 bits de baixo sobram).
 * Gerado por scripts/gerar-fonte.py: não edite à mão.
 */
#include "fonte.h"

{tabela('glifos', 12, g1, 2)}

{tabela('glifos_grandes', 16, g2, 2)}

static int indice(uint32_t codigo)
{{
    if (codigo >= 32 && codigo <= 126) {{
        return (int)codigo - 32;
    }}
    if (codigo >= 0xC0 && codigo <= 0xFF) {{
        return 95 + (int)(codigo - 0xC0);
    }}
    return '?' - 32;
}}

const uint8_t *fonte_glifo(uint32_t codigo)
{{
    return glifos[indice(codigo)];
}}

const uint8_t *fonte_glifo_grande(uint32_t codigo)
{{
    return glifos_grandes[indice(codigo)];
}}
'''
    with open('firmware/components/tela/fonte.c', 'w', encoding='utf-8', newline='\n') as f:
        f.write(texto)


if __name__ == '__main__':
    main()
