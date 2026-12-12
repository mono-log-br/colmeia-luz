"""Confere a netlist que o KiCad exporta do esquemático contra a lista do projeto.py: cada pino na rede certa, nenhuma
rede de pino único, nenhuma referência repetida e todo pino com ilha no footprint.
Uso: python conferir.py <arquivo.net> <pasta do KiCad>. Sai com erro se algo divergir."""

import os
import re
import sys
from collections import Counter

from projeto import PECAS

AQUI = os.path.dirname(os.path.abspath(__file__))
texto = open(sys.argv[1], encoding='utf-8').read()
no_kicad = {}
for bloco in re.split(r'\(net\s', texto)[1:]:
    nome = re.search(r'\(name "([^"]*)"', bloco).group(1)
    for ref, pino in re.findall(r'\(node\s+\(ref "([^"]+)"\)\s+\(pin "([^"]+)"', bloco):
        no_kicad[ref, pino] = nome

erros = []
redes = Counter()
for p in PECAS:
    for pino, rede in p['pinos'].items():
        redes[rede] += 1
        if no_kicad.get((p['ref'], pino)) != rede:
            erros.append('%s pino %s: esperava %s, o KiCad tem %s' % (p['ref'], pino, rede,
                                                                      no_kicad.get((p['ref'], pino))))
    biblioteca, footprint = p['footprint'].split(':')
    pasta = (os.path.join(AQUI, '..') if biblioteca == 'colmeia'
             else os.path.join(sys.argv[2], 'share', 'kicad', 'footprints'))
    arquivo = os.path.join(pasta, biblioteca + '.pretty', footprint + '.kicad_mod')
    ilhas = set(re.findall(r'\(pad "([^"]*)"', open(arquivo, encoding='utf-8').read()))
    erros += ['%s: sem a ilha %s em %s' % (p['ref'], pino, footprint) for pino in set(p['pinos']) - ilhas]
erros += ['rede de pino único: ' + rede for rede, n in redes.items() if n < 2]
erros += ['referência repetida: ' + ref for ref, n in Counter(p['ref'] for p in PECAS).items() if n > 1]
print('\n'.join(erros) or 'ok: %d peças, %d ligações' % (len(PECAS), sum(redes.values())))
sys.exit(bool(erros))
