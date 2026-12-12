"""Põe as peças de cada placa mínima no lugar proposto e tira as imagens. NÃO tem trilhas: serve para decidir o número de
canais e o tamanho. Roda com o Python do KiCad, depois do gerar.py. Uso: python posicionar.py

Coordenadas em mm, vistas por cima, y para baixo. Os bornes ficam nas bordas de baixo e de cima; a controladora fica à
esquerda, com a USB para fora da placa, e os componentes de cada canal ficam atrás do borne dele.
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
BORNE5V, CANAL = 12.7, 17.78                # largura dos bornes de 2 e de 3 vias
TAMANHO = {2: (54, 60), 4: (88, 52), 8: (88, 88)}
# A de 4 canais é a escolhida e segue a caixa (caixa/caixa.mjs, mesmas coordenadas): a controladora encosta na borda de
# trás, para o botão BOOT ficar no furo da parede, e os parafusos da caixa passam por estes furos.
FUROS = {4: [(4, 26.1), (50, 4), (84, 4), (84, 24)]}


def mm(v):
    return pcbnew.FromMM(v)


def V(x, y):
    return pcbnew.VECTOR2I(mm(x + O), mm(y + O))


def posicoes(n, largura, altura):
    """{referência: (x, y, rotação)}"""
    folga = (largura - BORNE5V - CANAL * min(n, 4)) / 2
    pos = {'J1': (folga + 3.25, altura - 12.4 + 1.0, 0)}
    y_meio = {2: 12.5, 4: 3.2, 8: 35.0}[n]                         # fileira de cima da controladora
    pos['U1'] = (12.5, y_meio, 0)
    x_dir = 43.5
    for ref, (x, y, g) in {'D2': (3.6, -5.5, 0), 'C2': (9.0, -5.5, 0), 'U2': (x_dir + 1.5, 12.5, 90),
                           'C3': (x_dir + 1.5, 7.0, 0)}.items():
        pos[ref] = (x if ref != 'U2' else x, y_meio + y, g)
    y_q = altura - 12.4 - 8.5
    pos['Q1'] = (folga + 6.0, y_q, 90)
    pos['R1'] = (folga + 1.5, y_q - 5.5 + 8.0, 90)
    if n == 2:
        pos['C1'], pos['D1'] = (x_dir, y_meio - 7.5, 0), (x_dir - 10, y_meio - 7.5, 0)
    else:
        pos['C1'], pos['D1'] = (x_dir + 12, y_meio + 3.0, 0), (x_dir + 12, y_meio + 11.5, 0)
    if n == 4:
        pos.update({'D2': (19, 26, 0), 'C2': (25, 26, 0), 'Q1': (11.7, y_q + 0.5, 90), 'R1': (4.5, 34.5, 90),
                    'C1': (58, 9, 0), 'D1': (60, 18, 0)})
    for k in range(n):
        cima = k >= 4
        x = folga + BORNE5V + CANAL * (k % 4)
        if cima:
            x = largura - folga - CANAL * (k - 4) - CANAL
        # deslocamentos a partir do canto de trás do borne; em cima tudo gira 180 graus
        local = {'J': (3.25, 0, 0), 'C0': (6.0, -8.5, 90), 'U': (9.2, -8.5, 0), 'C1': (12.5, -8.5, 90),
                 'R0': (9.2, -5.2, 0), 'R1': (3.4, -5.0, 0), 'D0': (3.2, -8.0, 0), 'R2': (15.2, -8.5, 90),
                 'R3': (14.6, -4.6, 0)}
        b = 10 * (k + 1)
        for nome, ref in (('J', 'J%d' % (k + 2)), ('C0', 'C%d' % b), ('U', 'U%d' % (11 + k)), ('C1', 'C%d' % (b + 1)),
                          ('R0', 'R%d' % b), ('R1', 'R%d' % (b + 1)), ('D0', 'D%d' % b), ('R2', 'R%d' % (b + 2)),
                          ('R3', 'R%d' % (b + 3))):
            dx, dy, g = local[nome]
            pos[ref] = ((x + CANAL - dx, 11.4 - dy, g + 180) if cima else (x + dx, altura - 11.4 + dy, g))
    return pos


def texto(placa, s, x, y, tam=1.0, g=0):
    t = pcbnew.PCB_TEXT(placa)
    t.SetText(s)
    t.SetPosition(V(x, y))
    t.SetLayer(pcbnew.F_SilkS)
    t.SetTextSize(pcbnew.VECTOR2I(mm(tam), mm(tam)))
    t.SetTextThickness(mm(tam * 0.15))
    t.SetTextAngleDegrees(g)
    placa.Add(t)


for p in projeto.PLACAS:
    n, pasta = p['canais'], os.path.join(AQUI, p['pasta'])
    L, A = TAMANHO[n]
    placa, redes = pcbnew.BOARD(), {}
    ligacoes = ler_netlist(os.path.join(pasta, 'colmeia.net'))
    pos = posicoes(n, L, A)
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
            cima = g == 180
            texto(placa, c['valor'], x + (-5.08 if cima else 5.08) * (0.5 if c['ref'] == 'J1' else 1),
                  y + (3.0 if cima else -3.0), 1.2)
    assert not pos, pos
    for k, (x, y) in enumerate(FUROS.get(n, [])):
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
        r = subprocess.run([cli, 'pcb', 'render', '-o', os.path.join(AQUI, 'imagens', '%d-canais-%s.png' % (n, vista)),
                            '-w', '1400', '-h', '1000', '--quality', 'high', '--background', 'opaque', *extra, arquivo],
                           capture_output=True, text=True)
        if r.returncode:
            print(r.stdout, r.stderr)
    print('ok: %d canais, %d x %d mm' % (n, L, A))
