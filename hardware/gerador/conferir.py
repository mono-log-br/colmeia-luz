"""Confere a netlist que o KiCad exporta do esquemático contra a lista do projeto: cada pino na rede certa, nenhuma
rede de pino único, nenhuma referência repetida e todo pino com ilha no footprint. Devolve a lista de erros."""

import os
import re
from collections import Counter


def ler_netlist(caminho):
    """{(referência, pino): rede}"""
    with open(caminho, encoding='utf-8') as f:
        texto = f.read()
    ligacoes = {}
    for bloco in re.split(r'\(net\s', texto)[1:]:
        nome = re.search(r'\(name "([^"]*)"', bloco).group(1)
        for ref, pino in re.findall(r'\(node\s+\(ref "([^"]+)"\)\s+\(pin "([^"]+)"', bloco):
            ligacoes[ref, pino] = nome
    return ligacoes


def conferir(pecas, pasta, kicad):
    no_kicad = ler_netlist(os.path.join(pasta, 'colmeia.net'))
    erros = []
    redes = Counter()
    for p in pecas:
        for pino, rede in p['pinos'].items():
            if not rede:
                continue
            redes[rede] += 1
            achou = no_kicad.get((p['ref'], pino))
            if achou != rede:
                erros.append('%s pino %s: esperava %s, o KiCad tem %s' % (p['ref'], pino, rede, achou))
        biblioteca, footprint = p['footprint'].split(':')
        raiz = pasta if biblioteca == 'colmeia' else os.path.join(kicad, 'share', 'kicad', 'footprints')
        with open(os.path.join(raiz, biblioteca + '.pretty', footprint + '.kicad_mod'), encoding='utf-8') as f:
            ilhas = set(re.findall(r'\(pad "([^"]*)"', f.read()))
        erros += ['%s: sem a ilha %s em %s' % (p['ref'], pino, footprint) for pino in set(p['pinos']) - ilhas]
    erros += ['rede de pino único: ' + rede for rede, n in redes.items() if n < 2]
    erros += ['referência repetida: ' + ref for ref, n in Counter(p['ref'] for p in pecas).items() if n > 1]
    print('%d peças, %d ligações, %d erros' % (len(pecas), sum(redes.values()), len(erros)))
    return erros
