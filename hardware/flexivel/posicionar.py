"""Põe as peças da placa flexível no lugar e tira as imagens, sem trilhas: as trilhas são do rotear.py.
Roda com o Python do KiCad, depois do gerar.py. Uso: python posicionar.py

Coordenadas em mm, vistas por cima, y para baixo. Tamanho, furos, bornes e controladora ficam onde estão na placa
mínima de 4 canais (../minima/posicionar.py), para servir a mesma caixa. O conversor de 5 V fica debaixo da controladora.
"""
import os
import subprocess
import sys

import pcbnew

sys.dont_write_bytecode = True
AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [AQUI, os.path.join(AQUI, '..', 'gerador')]
import projeto  # noqa: E402
from conferir import ler_netlist  # noqa: E402
from simbolos_kicad import KICAD  # noqa: E402

O = 50.0                                    # posição da placa na folha
L, A = 88, 52
FUROS = [(4, 26.1), (50, 4), (84, 4), (84, 24)]
X0 = [14.49 + 18.08 * k for k in range(4)]  # começo de cada canal
Y_BORNE = 40.6


def mm(v):
    return pcbnew.FromMM(v)


def V(x, y):
    return pcbnew.VECTOR2I(mm(x + O), mm(y + O))


def posicoes():
    """{referência: (x, y, rotação)}"""
    pos = {'J1': (4.74, Y_BORNE, 0), 'U1': (12.5, 3.2, 0), 'Q1': (11.7, 32.7, 270), 'R1': (16.6, 28.7, 270),
           'D3': (19.6, 25.6, 180), 'U2': (45.0, 15.7, 90), 'C3': (43.2, 7.6, 0), 'C1': (56.5, 9, 0), 'D1': (60, 18, 0),
           # debaixo da controladora, da esquerda para a direita: entrada, U3, indutor, saída, D2
           'C4': (7.0, 17.6, 90), 'U3': (11.0, 13.6, 0), 'C5': (13.0, 10.4, 0), 'L1': (16.4, 14.0, 0),
           'C6': (20.4, 14.0, 270), 'C7': (22.7, 14.0, 270), 'D2': (27.8, 14.0, 180), 'C2': (15.6, 7.0, 180)}
    pos.update({'R%d' % (10 * k + 12): (43.6 + 2.2 * k, 23.1, 270) for k in range(4)})
    # deslocamentos a partir do começo do canal: limite, chave, saída, entrada, LED e dado
    local = {'R0': (1.8, 35.4, 90), 'U': (5.8, 33.6, 270), 'C1': (9.9, 34.4, 90), 'C0': (11.1, 30.2, 0),
             'R1': (12.5, 34.6, 90), 'D0': (15.8, 32.6, 180), 'R3': (15.8, 35.8, 180), 'J': (3.25, Y_BORNE, 0)}
    for k, x in enumerate(X0):
        b = 10 * (k + 1)
        for nome, ref in (('J', 'J%d' % (k + 2)), ('C0', 'C%d' % b), ('U', 'U%d' % (11 + k)), ('C1', 'C%d' % (b + 1)),
                          ('R0', 'R%d' % b), ('R1', 'R%d' % (b + 1)), ('D0', 'D%d' % b), ('R3', 'R%d' % (b + 3))):
            dx, y, g = local[nome]
            pos[ref] = (x + dx, y, g)
    return pos


def texto(placa, s, x, y, tam=1.0, g=0, verso=False):
    t = pcbnew.PCB_TEXT(placa)
    t.SetText(s)
    t.SetPosition(V(x, y))
    t.SetLayer(pcbnew.B_SilkS if verso else pcbnew.F_SilkS)
    t.SetMirrored(verso)
    t.SetTextSize(pcbnew.VECTOR2I(mm(tam), mm(tam)))
    t.SetTextThickness(mm(tam * 0.15))
    t.SetTextAngleDegrees(g)
    placa.Add(t)


for p in projeto.PLACAS:
    n, pasta = p['canais'], os.path.join(AQUI, p['pasta'])
    placa, redes = pcbnew.BOARD(), {}
    ligacoes = ler_netlist(os.path.join(pasta, 'colmeia.net'))
    pos = posicoes()
    for c in p['pecas']:
        bib, nome = c['footprint'].split(':')
        raiz = pasta if bib == 'colmeia' else os.path.join(KICAD, 'share', 'kicad', 'footprints')
        fp = pcbnew.FootprintLoad(os.path.join(raiz, bib + '.pretty'), nome)
        fp.SetFPID(pcbnew.LIB_ID(bib, nome))
        fp.SetReference(c['ref'])
        fp.SetValue(c['valor'])
        fp.Reference().SetLayer(pcbnew.F_Fab)
        x, y, g = pos.pop(c['ref'])
        fp.SetPosition(V(x, y))
        fp.SetOrientationDegrees(g)
        placa.Add(fp)
        for ilha in fp.Pads():
            rede = ligacoes.get((c['ref'], ilha.GetNumber()))
            if rede:
                if rede not in redes:
                    redes[rede] = pcbnew.NETINFO_ITEM(placa, rede)
                    placa.Add(redes[rede])
                ilha.SetNet(redes[rede])
        if c['ref'].startswith('J'):
            # ao lado das ilhas da chave, que chegam perto do borne
            texto(placa, c['valor'], x + (-0.4 if c['ref'] == 'J1' else 8.65), y - 2.7, 0.9)
            if n == 4:
                for k, s in enumerate(('V+', 'GND') if c['ref'] == 'J1' else ('V+', 'D', 'GND')):
                    texto(placa, s, x + 5.08 * k, y + 9.8, 1.0, verso=True)
    assert not pos, pos
    for k, (x, y) in enumerate(FUROS):
        fp = pcbnew.FootprintLoad(os.path.join(KICAD, 'share', 'kicad', 'footprints', 'MountingHole.pretty'),
                                  'MountingHole_3.2mm_M3')
        fp.SetReference('H%d' % (k + 1))
        fp.Reference().SetLayer(pcbnew.F_Fab)
        fp.SetPosition(V(x, y))
        placa.Add(fp)
    contorno = pcbnew.PCB_SHAPE(placa)
    contorno.SetShape(pcbnew.SHAPE_T_RECT)
    contorno.SetStart(V(0, 0))
    contorno.SetEnd(V(L, A))
    contorno.SetLayer(pcbnew.Edge_Cuts)
    contorno.SetWidth(mm(0.1))
    placa.Add(contorno)
    arquivo = os.path.join(pasta, 'colmeia.kicad_pcb')
    pcbnew.SaveBoard(arquivo, placa)
    # peças por cima umas das outras (os bornes encostam um no outro de propósito)
    caixas = {f.GetReference(): f.GetCourtyard(pcbnew.F_CrtYd) for f in placa.GetFootprints()}
    refs = sorted(caixas)
    for i, a in enumerate(refs):
        for b in refs[i + 1:]:
            if a[0] == b[0] == 'J':
                continue
            comum = pcbnew.SHAPE_POLY_SET(caixas[a])
            comum.BooleanIntersection(caixas[b])
            if comum.Area() > 1e9:
                print('  %d canais: %s e %s se tocam (%.1f mm2)' % (n, a, b, comum.Area() / 1e12))
    os.makedirs(os.path.join(AQUI, 'imagens'), exist_ok=True)
    cli = os.path.join(KICAD, 'bin', 'kicad-cli')
    for vista, extra in (('cima', []), ('perspectiva', ['--rotate', '-35,0,20', '--perspective', '--zoom', '0.8'])):
        r = subprocess.run([cli, 'pcb', 'render', '-o', os.path.join(AQUI, 'imagens', 'placa-%s.png' % vista),
                            '-w', '1400', '-h', '1000', '--quality', 'high', '--background', 'opaque', *extra, arquivo],
                           capture_output=True, text=True)
        if r.returncode:
            print(r.stdout, r.stderr)
    print('ok: %d x %d mm' % (L, A))
