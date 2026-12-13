"""Põe as peças de cada placa mínima no lugar e tira as imagens, sem trilhas: as da placa de 4 canais são do rotear.py.
Roda com o Python do KiCad, depois do gerar.py. Uso: python posicionar.py [canais], por exemplo posicionar.py 4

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
from biblioteca import caixa3d, gravar  # noqa: E402
from conferir import ler_netlist  # noqa: E402
from simbolos_kicad import KICAD  # noqa: E402

O = 50.0                                    # posição da placa na folha
BORNE5V, CANAL = 12.7, 17.78                # largura dos bornes de 2 e de 3 vias
TAMANHO = {2: (54, 60), 4: (88, 52), 8: (88, 88)}
# A de 4 canais é a escolhida e segue a caixa (caixa/caixa.mjs, mesmas coordenadas): a controladora encosta na borda de
# trás, para o botão BOOT ficar no furo da parede, e os parafusos da caixa passam por estes furos.
Y_FIO = 47.2                                # fileira da frente dos pinos WAGO: o corpo passa 0,55 mm da borda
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
        # corrente: borne J1, aleta do Q1 (embaixo), pernas do Q1 (em cima) e a faixa de 5 V que corre para a direita
        pos.update({'J1': (6.65, Y_FIO, 0), 'Q1': (11.7, 32.7, 270), 'R1': (16.6, 28.7, 270), 'D2': (8.3, 15, 270),
                    'C2': (4.6, 13.5, 270), 'C3': (43.2, 7.6, 0), 'C1': (58, 9, 0), 'D1': (60, 18, 0)})
        pos.update({'R%d' % (10 * k + 12): (43.6 + 2.2 * k, 23.1, 270) for k in range(4)})
    for k in range(n):
        cima = k >= 4
        x = folga + BORNE5V + CANAL * (k % 4)
        if cima:
            x = largura - folga - CANAL * (k - 4) - CANAL
        # deslocamentos a partir do canto de trás do borne; em cima tudo gira 180 graus
        local = {'J': (3.25, 0, 0), 'C0': (6.0, -8.5, 90), 'U': (9.2, -8.5, 0), 'C1': (12.5, -8.5, 90),
                 'R0': (9.2, -5.2, 0), 'R1': (3.4, -5.0, 0), 'D0': (3.2, -8.0, 0), 'R2': (15.2, -8.5, 90),
                 'R3': (14.6, -4.6, 0)}
        if n == 4:                             # borne WAGO: origem na ilha da frente, corpo de 4,15 + 5 + 5,35 mm
            local = {'J': (5.33, Y_FIO - altura + 11.4, 0), 'C0': (13.5, -8.5, 270), 'U': (10.4, -8.5, 0),
                     'C1': (7.2, -8.5, 270), 'R0': (10.4, -5.2, 0), 'R1': (2.9, -5.1, 180), 'D0': (2.8, -8.0, 180),
                     'R3': (14.9, -4.8, 180)}
        b = 10 * (k + 1)
        for nome, ref in (('J', 'J%d' % (k + 2)), ('C0', 'C%d' % b), ('U', 'U%d' % (11 + k)), ('C1', 'C%d' % (b + 1)),
                          ('R0', 'R%d' % b), ('R1', 'R%d' % (b + 1)), ('D0', 'D%d' % b), ('R2', 'R%d' % (b + 2)),
                          ('R3', 'R%d' % (b + 3))):
            if nome not in local:
                continue
            dx, dy, g = local[nome]
            pos[ref] = ((x + CANAL - dx, 11.4 - dy, g + 180) if cima else (x + dx, altura - 11.4 + dy, g))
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


def modelo_wago(pasta, vias):
    """Caixa 3D do borne, com as medidas da folha de dados; o KiCad instalado não traz o modelo."""
    x1, cinza, laranja = 3.5 * vias - 0.94, '0.42 0.43 0.45', '0.90 0.33 0.05'
    s = '#VRML V2.0 utf8\n' + caixa3d(-2.44, -9.15, 0, x1, 5.35, 10.4, cinza) + caixa3d(-2.44, -9.15, 10.4, x1, -5, 12.7, cinza)
    for k in range(vias):
        s += caixa3d(3.5 * k - 1.55, -5, 10.4, 3.5 * k + 1.55, 7.43, 12.75, laranja)
        s += caixa3d(3.5 * k - 1.2, 5.3, 2, 3.5 * k + 1.2, 5.4, 6.5, '0.03 0.03 0.03')
    gravar(pasta, 'modelos/wago%d.wrl' % vias, s)


for p in projeto.PLACAS:
    if len(sys.argv) > 1 and str(p['canais']) not in sys.argv[1:]:
        continue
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
        if 'WAGO' in nome:
            vias = int(nome.split('_1x')[1][:2])
            modelo_wago(pasta, vias)
            m = pcbnew.FP_3DMODEL()
            m.m_Filename = '${KIPRJMOD}/modelos/wago%d.wrl' % vias
            fp.Models().clear()
            fp.Models().push_back(m)
            for d in list(fp.GraphicalItems()):          # o corpo passa da borda: a serigrafia para antes dela
                if d.GetLayer() != pcbnew.F_SilkS:
                    continue
                if d.GetBoundingBox().GetTop() > mm(O + A - 0.3):
                    fp.Remove(d)
                elif d.GetBoundingBox().GetBottom() > mm(O + A - 0.3):
                    for ponta, mudar in ((d.GetStart(), d.SetStart), (d.GetEnd(), d.SetEnd)):
                        if ponta.y > mm(O + A - 0.3):
                            mudar(pcbnew.VECTOR2I(ponta.x, mm(O + A - 0.3)))
            texto(placa, c['valor'], x - (3.6 if vias == 2 else 4.3), y - 2, 1.2, 90)
            for k, s in enumerate(('5V', 'D', 'GND') if vias == 3 else ('5V', 'GND')):
                texto(placa, s, x + 3.5 * k, y + 2.4, 1.0, verso=True)
        elif c['ref'].startswith('J'):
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
