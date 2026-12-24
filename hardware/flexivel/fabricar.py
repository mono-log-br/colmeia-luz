"""Gera os arquivos de fabricação da placa flexível, no formato da JLCPCB, em placa/fabricacao/: gerbers e furos
(zip), lista de peças (bom.csv) e posições (posicoes.csv). Roda com o Python do KiCad, depois do rotear.py.

As rotações do TSSOP-20 e do TO-252 foram conferidas na tela de montagem da JLCPCB com a placa mínima. As do SOIC-8 e do
TSOT-23-6 seguem a mesma regra, mas AINDA NÃO FORAM CONFERIDAS lá: confira U3 e U11 a U14 antes de pedir.
"""
import csv
import os
import shutil
import subprocess
import sys
import zipfile

import pcbnew

sys.dont_write_bytecode = True
AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [AQUI, os.path.join(AQUI, '..', 'gerador')]
import projeto  # noqa: E402
from simbolos_kicad import KICAD  # noqa: E402

PASTA = os.path.join(AQUI, 'placa')
ARQUIVO, SAIDA = os.path.join(PASTA, 'colmeia.kicad_pcb'), os.path.join(PASTA, 'fabricacao')
TEMPORARIA = os.path.join(SAIDA, 'gerbers')
ROTACAO = {'SOIC-8': 270, 'TSOT-23-6': 270, 'TSSOP-20': 270, 'TO-252-2': 180}
SOQUETE = ('Soquete 1x9 2.54 mm', 'PM254V-11-09-H85', 'C46595974')


def cli(*argumentos):
    r = subprocess.run([os.path.join(KICAD, 'bin', 'kicad-cli'), 'pcb', *argumentos], capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stdout + r.stderr)


def escrever(nome, linhas):
    with open(os.path.join(SAIDA, nome), 'w', encoding='utf-8', newline='') as f:
        csv.writer(f, lineterminator='\n').writerows(linhas)


shutil.rmtree(SAIDA, ignore_errors=True)
os.makedirs(TEMPORARIA)
cli('export', 'gerbers', '--layers', 'F.Cu,B.Cu,F.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts',
    '--no-protel-ext', '--subtract-soldermask', '-o', TEMPORARIA + os.sep, ARQUIVO)
cli('export', 'drill', '--format', 'excellon', '--excellon-separate-th', '-o', TEMPORARIA + os.sep, ARQUIVO)
with zipfile.ZipFile(os.path.join(SAIDA, 'gerbers.zip'), 'w', zipfile.ZIP_DEFLATED) as z:
    for nome in sorted(os.listdir(TEMPORARIA)):
        z.write(os.path.join(TEMPORARIA, nome), nome)
shutil.rmtree(TEMPORARIA)

pecas = {c['ref']: c for p in projeto.PLACAS if p['canais'] == 4 for c in p['pecas']}
grupos, posicoes = {}, []
for f in sorted(pcbnew.LoadBoard(ARQUIVO).GetFootprints(), key=lambda f: f.GetReference()):
    ref = f.GetReference()
    if ref not in pecas:
        continue                                                        # furos de fixação
    c, nome = pecas[ref], str(f.GetFPID().GetLibItemName())
    ilhas = [(pcbnew.ToMM(p.GetPosition().x), pcbnew.ToMM(p.GetPosition().y)) for p in f.Pads()]
    if ref == 'U1':                                                     # os dois soquetes da controladora
        itens = [('S1', [i for i in ilhas if i[1] < 60], SOQUETE), ('S2', [i for i in ilhas if i[1] > 60], SOQUETE)]
    else:
        assert c['lcsc'], 'sem código da peça: ' + ref
        itens = [(ref, ilhas, (c['valor'] if not ref.startswith('J') else c['modelo'], nome, c['lcsc']))]
    for r, lista, dados in itens:
        xs, ys = zip(*lista)
        if c['montagem'] == 'mao':                                      # pino passante: a JLCPCB usa o centro
            x, y = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
        else:
            x, y = pcbnew.ToMM(f.GetPosition().x), pcbnew.ToMM(f.GetPosition().y)
        if nome.startswith('TO-252'):                                   # a JLCPCB conta do meio das ilhas, não do corpo
            caixas = [p.GetBoundingBox() for p in f.Pads() if p.GetNumber()]
            x = pcbnew.ToMM(min(q.GetLeft() for q in caixas) + max(q.GetRight() for q in caixas)) / 2
            y = pcbnew.ToMM(min(q.GetTop() for q in caixas) + max(q.GetBottom() for q in caixas)) / 2
        giro = f.GetOrientationDegrees() + next((g for k, g in ROTACAO.items() if nome.startswith(k)), 0)
        posicoes.append((r, '%.3fmm' % x, '%.3fmm' % -y, 'Top', '%g' % (giro % 360)))
        grupos.setdefault(dados, []).append(r)
escrever('bom.csv', [('Comment', 'Designator', 'Footprint', 'JLCPCB Part #')]
         + [(d[0], ','.join(refs), d[1], d[2]) for d, refs in grupos.items()])
escrever('posicoes.csv', [('Designator', 'Mid X', 'Mid Y', 'Layer', 'Rotation')] + posicoes)
print('%d peças em %d itens; %s' % (len(posicoes), len(grupos), ', '.join(sorted(os.listdir(SAIDA)))))
