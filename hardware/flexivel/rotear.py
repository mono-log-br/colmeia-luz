"""Roteia a placa flexível e passa o DRC. Roda com o Python do KiCad, depois do posicionar.py, que refaz a placa sem
trilhas. Uso: python rotear.py. É o ../minima/rotear.py com as áreas e a ordem desta placa.

A corrente das fitas vai por áreas de cobre, desenhadas aqui: ENTRADA, VFITA e FITAV_n em cima, GND embaixo (e em cima
no que sobra). As trilhas finas são achadas por busca A* numa grade de 0,1 mm, com a folga de cada rede. Coordenadas em
mm, iguais às do posicionar.py.
"""
import heapq
import json
import math
import os
import re
import subprocess
import sys

import numpy as np
import pcbnew

sys.dont_write_bytecode = True
AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [AQUI, os.path.join(AQUI, '..', 'gerador')]
from simbolos_kicad import KICAD  # noqa: E402

PASTA = os.path.join(AQUI, 'placa')
ARQUIVO = os.path.join(PASTA, 'colmeia.kicad_pcb')
O, L, A = 50.0, 88.0, 52.0
PASSO, FOLGA, BORDA = 0.1, 0.2, 0.5
VIA, FURO = 0.6, 0.3
F, B = pcbnew.F_Cu, pcbnew.B_Cu
NX, NY = round(L / PASSO) + 1, round(A / PASSO) + 1
GX, GY = np.meshgrid(np.arange(NX) * PASSO, np.arange(NY) * PASSO, indexing='ij')
ANTENA = (34.2, 0, 41.2, 21.6)              # sem cobre nenhum debaixo da antena da controladora
X0 = [14.49 + 18.08 * k for k in range(4)]  # começo de cada canal, como no posicionar.py

mm = pcbnew.FromMM
V = lambda x, y: pcbnew.VECTOR2I(mm(float(x + O)), mm(float(y + O)))
placa = pcbnew.LoadBoard(ARQUIVO)
assert not placa.GetTracks(), 'a placa já tem trilhas: rode antes posicionar.py'
redes = {str(n): c for n, c in placa.GetNetsByName().items()}

# ---------------------------------------------------------------- áreas de cobre
CORREDOR = [(5.8, 34.9), (13.4, 34.9), (13.4, 36.6), (11.0, 37.5), (6.9, 38.2), (6.9, 49.6), (1.6, 49.6), (1.6, 38.2),
            (5.8, 38.2)]
AREAS = [
    ('ENTRADA', [F], 3, [(5.2, 30.2), (15.2, 30.2), (15.2, 37.6), (8.4, 39.0), (8.4, 49.6), (3.0, 49.6), (3.0, 37.0),
                         (5.2, 37.0)]),
    ('VFITA', [F], 2, [(5.0, 12.0), (11.2, 12.0), (11.2, 22.2), (51.0, 22.2), (51.0, 4.5), (64, 4.5), (64, 22.2),
                       (80, 22.2), (84.0, 28.5), (84.0, 32.3), (16.2, 32.3), (16.2, 29.9), (5.0, 29.9)]),
    ('GND', [F, B], 0, [(0.5, 0.5), (87.5, 0.5), (87.5, 51.5), (0.5, 51.5)]),
] + [('FITAV_%d' % (k + 1), [F], 4, [(X0[k] + x, y) for x, y in CORREDOR]) for k in range(4)]


def contornar(zona, pontos):
    # pelo AddPolygon, que copia: o SetOutline fica com o ponteiro do Python e derruba o programa
    linha = pcbnew.VECTOR_VECTOR2I()
    for x, y in pontos:
        linha.append(V(x, y))
    zona.AddPolygon(linha)


def por_areas():
    for rede, camadas, prioridade, pontos in AREAS:
        for camada in camadas:
            z = pcbnew.ZONE(placa)
            z.SetLayer(camada)
            z.SetNet(redes[rede])
            contornar(z, pontos)
            z.SetAssignedPriority(prioridade)
            z.SetLocalClearance(mm(FOLGA))
            z.SetMinThickness(mm(0.25))
            z.SetThermalReliefGap(mm(0.25))
            z.SetThermalReliefSpokeWidth(mm(0.5))
            # corrente alta: cobre cheio até a ilha; no GND, alívio para dar para soldar
            z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL if rede == 'GND' else pcbnew.ZONE_CONNECTION_FULL)
            z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
            placa.Add(z)
    z = pcbnew.ZONE(placa)
    z.SetIsRuleArea(True)
    z.SetLayerSet(pcbnew.LSET.AllCuMask(2))
    x0, y0, x1, y1 = ANTENA
    contornar(z, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    z.SetDoNotAllowZoneFills(True)
    z.SetDoNotAllowTracks(True)
    z.SetDoNotAllowVias(True)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowFootprints(False)
    z.SetZoneName('ANTENA')
    placa.Add(z)
    for f in placa.GetFootprints():          # o fio da fita volta pelo GND dos bornes: sem alívio
        if f.GetReference().startswith('J'):
            for p in f.Pads():
                p.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)


# ---------------------------------------------------------------- obstáculos: (rede, camadas, distância à grade)
obstaculos = []


class SemCaminho(Exception):
    pass


def dist_retangulo(x0, y0, x1, y1):
    return np.hypot(np.maximum(np.maximum(x0 - GX, GX - x1), 0), np.maximum(np.maximum(y0 - GY, GY - y1), 0))


def dist_trecho(a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = np.clip(((GX - a[0]) * dx + (GY - a[1]) * dy) / (dx * dx + dy * dy or 1), 0, 1)
    return np.hypot(GX - a[0] - t * dx, GY - a[1] - t * dy)


ilhas = {}                                    # rede -> [(camadas, x, y, retângulo)]
novas = []                                    # trilhas e vias
furos = []                                    # (distância à borda do furo): via não pode ficar a menos de 0,25 mm
for f in placa.GetFootprints():
    for p in f.Pads():
        c, cx = p.GetPosition(), p.GetBoundingBox()
        x, y = pcbnew.ToMM(c.x) - O, pcbnew.ToMM(c.y) - O
        r = [pcbnew.ToMM(v) - O for v in (cx.GetLeft(), cx.GetTop(), cx.GetRight(), cx.GetBottom())]
        camadas = [k for k, cam in enumerate((F, B)) if p.IsOnLayer(cam)]
        if p.GetDrillSize().x:
            furos.append(np.hypot(GX - x, GY - y) - pcbnew.ToMM(p.GetDrillSize().x) / 2)
        if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
            # parafuso M3: a cabeça e o plástico ficam em volta; 1 mm sem trilha
            obstaculos.append((None, [0, 1], np.hypot(GX - x, GY - y) - pcbnew.ToMM(p.GetDrillSize().x) / 2 - 0.8))
            continue
        if not camadas:
            continue
        obstaculos.append((p.GetNetname() or None, camadas, dist_retangulo(*r)))
        if p.GetNetname():
            ilhas.setdefault(p.GetNetname(), []).append((f.GetReference() + '.' + p.GetNumber(), camadas, x, y, r))
LONGE_DAS_ILHAS = np.ones(GX.shape, bool)       # via dentro da ilha suga a solda, mesmo sendo da mesma rede
for lista in ilhas.values():
    for _, _, _, _, r in lista:
        LONGE_DAS_ILHAS &= dist_retangulo(*r) >= VIA / 2 + 0.06
obstaculos.append((None, [0, 1], dist_retangulo(*ANTENA) - FOLGA))
BEIRA = np.minimum(np.minimum(GX, L - GX), np.minimum(GY, A - GY))


def dentro(pontos):
    """grade dentro do polígono (cruzamentos de uma reta horizontal)"""
    m = np.zeros(GX.shape, bool)
    for (xa, ya), (xb, yb) in zip(pontos, pontos[1:] + pontos[:1]):
        if ya != yb:
            m ^= ((ya > GY) != (yb > GY)) & (GX < (xb - xa) * (GY - ya) / (yb - ya) + xa)
    return m


# cruzar em cima uma área de corrente alta custa caro; atravessar por baixo corta o GND, e custa um pouco
CUSTO = np.ones((2, NX, NY))
for rede, camadas, _, pontos in AREAS:
    if rede != 'GND':
        CUSTO[0][dentro(pontos)] = 12
CUSTO[1] = 1.6
CUSTO[1][:, round(37 / PASSO):] = 6          # faixa por onde volta a corrente das fitas


def mapas(rede, largura):
    livre = [BEIRA >= BORDA + largura / 2] * 2
    via = LONGE_DAS_ILHAS & (BEIRA >= BORDA + VIA / 2)
    for r, camadas, d in obstaculos:
        if r == rede:
            continue
        for k in camadas:
            livre[k] = livre[k] & (d >= FOLGA + largura / 2 - 1e-6)
        via = via & (d >= FOLGA + VIA / 2 - 1e-6)
    for d in furos:
        via = via & (d >= 0.25 + FURO / 2)
    return np.stack(livre), via & livre[0] & livre[1]


def buscar(rede, largura, origem, destino, custo_via=25):
    """A* das células de origem até as de destino (conjuntos de (camada, i, j)); devolve o caminho"""
    livre, via = (m.tolist() for m in mapas(rede, largura))   # listas: o laço em Python fica bem mais rápido
    custo_de = CUSTO.tolist()
    di = [c[1] for c in destino]
    dj = [c[2] for c in destino]
    i0, i1, j0, j1 = min(di), max(di), min(dj), max(dj)
    h = lambda i, j: 1.5 * math.hypot(max(i0 - i, 0, i - i1), max(j0 - j, 0, j - j1))   # 1,5: mais rápido, quase ótimo
    g, pai, fila, visto = {}, {}, [], set()
    for c in origem:
        g[c] = 0
        heapq.heappush(fila, (h(c[1], c[2]), c))
    while fila:
        _, c = heapq.heappop(fila)
        if c in visto:
            continue
        visto.add(c)
        if c in destino:
            caminho = [c]
            while c in pai:
                c = pai[c]
                caminho.append(c)
            return caminho[::-1]
        k, i, j = c
        vizinhos = [((k, i + a, j + b), (1.4142 if a and b else 1.0) * custo_de[k][i][j])
                    for a in (-1, 0, 1) for b in (-1, 0, 1)
                    if (a or b) and 0 <= i + a < NX and 0 <= j + b < NY and livre[k][i + a][j + b]]
        if via[i][j]:
            vizinhos.append(((1 - k, i, j), custo_via))
        for n, custo in vizinhos:
            t = g[c] + custo
            if t < g.get(n, 1e9):
                g[n], pai[n] = t, c
                heapq.heappush(fila, (t + h(n[1], n[2]), n))
    raise SemCaminho('sem caminho para %s' % rede)


def desenhar(rede, largura, caminho, x_y_inicio=None, x_y_fim=None):
    """junta as células alinhadas em segmentos, cria as trilhas e as vias, e as registra como obstáculo"""
    p = lambda c: (c[1] * PASSO, c[2] * PASSO)
    cantos = [caminho[0]]
    for a, b, c in zip(caminho, caminho[1:], caminho[2:]):
        if (b[0] - a[0], b[1] - a[1], b[2] - a[2]) != (c[0] - b[0], c[1] - b[1], c[2] - b[2]):
            cantos.append(b)
    cantos.append(caminho[-1])
    trechos = [(a[0], p(a), p(b)) for a, b in zip(cantos, cantos[1:]) if a[0] == b[0] and a != b]
    for ponta, c in ((x_y_inicio, caminho[0]), (x_y_fim, caminho[-1])):
        if ponta and np.hypot(ponta[0] - p(c)[0], ponta[1] - p(c)[1]) > 1e-3:
            trechos.append((c[0], ponta, p(c)))
    for k, a, b in trechos:
        t = pcbnew.PCB_TRACK(placa)
        t.SetStart(V(*a))
        t.SetEnd(V(*b))
        t.SetWidth(mm(largura))
        t.SetLayer((F, B)[k])
        t.SetNet(redes[rede])
        novas.append(t)
        obstaculos.append((rede, [k], dist_trecho(a, b) - largura / 2))
    for a, b in zip(cantos, cantos[1:]):
        if a[0] != b[0]:
            por_via(rede, *p(a))


def por_via(rede, x, y):
    v = pcbnew.PCB_VIA(placa)
    v.SetPosition(V(x, y))
    v.SetWidth(mm(VIA))
    v.SetDrill(mm(FURO))
    v.SetNet(redes[rede])
    novas.append(v)
    d = np.hypot(GX - x, GY - y)
    obstaculos.append((rede, [0, 1], d - VIA / 2))
    furos.append(d - FURO / 2)


def celula(x, y, camadas):
    return {(k, round(x / PASSO), round(y / PASSO)) for k in camadas}


def ligar(rede, largura, so=None):
    """liga as ilhas da rede (ou só as da lista), sempre a mais próxima do que já está ligado"""
    faltam = [i for i in ilhas[rede] if so is None or i[0] in so]
    arvore = celula(faltam[0][2], faltam[0][3], faltam[0][1])
    centro = {c: (faltam[0][2], faltam[0][3]) for c in arvore}
    faltam = faltam[1:]
    while faltam:
        perto = lambda i: min(np.hypot(c[1] * PASSO - i[2], c[2] * PASSO - i[3]) for c in arvore)
        alvo = min(faltam, key=perto)
        faltam.remove(alvo)
        fim = celula(alvo[2], alvo[3], alvo[1])
        caminho = buscar(rede, largura, arvore, fim)
        trocas = [b for a, b in zip(caminho, caminho[1:]) if a[0] != b[0]]
        if any(math.hypot(a[1] - b[1], a[2] - b[2]) * PASSO < FURO + 0.3 for i, a in enumerate(trocas) for b in trocas[:i]):
            caminho = buscar(rede, largura, arvore, fim, custo_via=400)   # duas vias coladas: os furos se tocariam
        desenhar(rede, largura, caminho, centro.get(caminho[0]), (alvo[2], alvo[3]))
        for c in fim:
            centro[c] = (alvo[2], alvo[3])
        arvore |= set(caminho) | fim


FINAS = ('U2.', 'U1.', 'U3.')              # ilhas estreitas: trilha de 0,25 mm até a via


def descer_ao_gnd(nome, x, y):
    """liga uma ilha de superfície ao GND de baixo pela via livre mais próxima"""
    _, via = mapas('GND', 0.25 if nome[:3] in FINAS else 0.4)
    d = np.where(via, np.hypot(GX - x, GY - y), 1e9)
    largura = 0.25 if nome[:3] in FINAS else 0.4
    livre, _ = mapas('GND', largura)
    for _ in range(300):
        i, j = np.unravel_index(np.argmin(d), d.shape)
        if d[i, j] > 4:
            break
        # reta da ilha até a via, sem encostar em nada
        n = 40
        if all(livre[0, round((x + (i * PASSO - x) * t / n) / PASSO), round((y + (j * PASSO - y) * t / n) / PASSO)]
               for t in range(n + 1)):
            desenhar('GND', largura, [(0, i, j)], (x, y))
            por_via('GND', i * PASSO, j * PASSO)
            return
        d[max(i - 1, 0):i + 2, max(j - 1, 0):j + 2] = 1e9
    raise SemCaminho('sem via de GND para ' + nome)


# ---------------------------------------------------------------- roteamento, do mais apertado ao mais folgado
def descer_todas():
    for nome, camadas, x, y, _ in ilhas['GND']:
        if camadas == [0]:
            descer_ao_gnd(nome, x, y)


ORDEM = ([(r + str(n), ligar, (r + str(n), w)) for r, w in (('LIMITE', 0.25), ('LED_', 0.25)) for n in range(1, 5)]
         + [('SAIDA%d' % n, ligar, ('SAIDA%d' % n, 0.25)) for n in (4, 2, 3, 1)]
         + [('DADOS%d' % n, ligar, ('DADOS%d' % n, 0.25)) for n in (4, 3, 2, 1)]
         + [('CHAVE', ligar, ('CHAVE', 0.5)), ('BST', ligar, ('BST', 0.3)), ('GND', descer_todas, ()),
            ('PORTA', ligar, ('PORTA', 0.3)), ('5V', ligar, ('5V', 0.4)), ('VSYS', ligar, ('VSYS', 0.6))]
         + [('DADO%d' % n, ligar, ('DADO%d' % n, 0.3)) for n in range(1, 5)])
base = len(obstaculos), len(furos)
for tentativa in range(40):
    del obstaculos[base[0]:], furos[base[1]:]
    novas.clear()
    for k, (nome, funcao, argumentos) in enumerate(ORDEM):
        try:
            funcao(*argumentos)
            print('   ', nome, flush=True)
        except SemCaminho as e:              # a rede que ficou presa passa na frente, e começa tudo de novo
            print('  tentativa %d: %s' % (tentativa + 1, e), flush=True)
            ORDEM.insert(max(k - 3, 0), ORDEM.pop(k))
            break
    else:
        break
else:
    sys.exit('não roteou')

# vias que ligam os dois planos de GND, onde houver lugar, a cada 5 mm
_, via = mapas('GND', 0.4)
for rede, _, _, pontos in AREAS:
    if rede != 'GND':
        via &= ~dentro(pontos)
costura = 0
for i in range(15, NX - 10, 50):
    for j in range(15, NY - 10, 50):
        if via[i, j]:
            por_via('GND', i * PASSO, j * PASSO)
            costura += 1

for t in novas:                                # só agora vão para a placa: tentativa perdida não deixa rastro
    placa.Add(t)
por_areas()
for s, x, y, tam in (('colmeia-luz  flexivel  rev 1', 66, 47.9 - 18.2, 1.0),):
    t = pcbnew.PCB_TEXT(placa)
    t.SetText(s + '\nentrada: 5 a 24 V, no maximo 26 V')
    t.SetPosition(V(x, y))
    t.SetLayer(pcbnew.B_SilkS)
    t.SetMirrored(True)
    t.SetTextSize(pcbnew.VECTOR2I(mm(tam), mm(tam)))
    t.SetTextThickness(mm(0.15))
    placa.Add(t)


def logotipo(x, y, largura):
    """serigrafia do logo da mono.log; as casas a 14% de opacidade ficam de fora, porque a tinta é uma cor só"""
    with open(os.path.join(AQUI, '..', 'completa', 'modelo3d', 'logo.svg'), encoding='utf-8') as f:
        svg = f.read()
    escala = largura / float(re.search(r'viewBox="0 0 ([\d.]+)', svg)[1])
    cheios, vazados = pcbnew.SHAPE_POLY_SET(), pcbnew.SHAPE_POLY_SET()
    for d in re.findall(r'<path fill="[^"]+" d="([^"]+)"', svg):
        for parte in re.findall(r'M[^M]+', d):
            pontos = []
            for letra, numeros in re.findall(r'([MLHVQA])([^A-Z]*)', parte):
                n = [float(v) for v in re.findall(r'-?[\d.]+', numeros)]
                px, py = pontos[-1] if pontos else (0, 0)
                if letra in 'ML':
                    pontos += zip(n[::2], n[1::2])
                elif letra == 'H':
                    pontos.append((n[0], py))
                elif letra == 'V':
                    pontos.append((px, n[0]))
                else:
                    # A: só há quartos de círculo no sentido horário; o canto é o ponto de controle da curva
                    cx, cy, fx, fy = n if letra == 'Q' else ((n[5], py) if (n[5] - px) * (n[6] - py) > 0 else (px, n[6])) + (n[5], n[6])
                    peso = 1 if letra == 'Q' else 0.7071
                    for k in range(1, 9):
                        s = k / 8
                        q, w, e = (1 - s) ** 2, 2 * s * (1 - s) * peso, s * s
                        pontos.append(((q * px + w * cx + e * fx) / (q + w + e), (q * py + w * cy + e * fy) / (q + w + e)))
            area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(pontos, pontos[1:] + pontos[:1]))
            destino = cheios if area > 0 else vazados
            destino.NewOutline()
            for u, v in pontos:
                q = V(x + u * escala, y + v * escala)
                destino.Append(q.x, q.y)
    cheios.Simplify()
    vazados.Simplify()
    cheios.BooleanSubtract(vazados)
    cheios.Fracture()
    for k in range(cheios.OutlineCount()):
        s = pcbnew.PCB_SHAPE(placa, pcbnew.SHAPE_T_POLY)
        s.SetPolyShape(pcbnew.SHAPE_POLY_SET(cheios.Outline(k)))
        s.SetLayer(pcbnew.F_SilkS)
        s.SetFilled(True)
        s.SetWidth(0)
        placa.Add(s)


logotipo(65.8, 11.6, 19.5)
pcbnew.SaveBoard(ARQUIVO, placa)

# ---------------------------------------------------------------- conferência (o kicad-cli preenche as áreas e grava)
cli = os.path.join(KICAD, 'bin', 'kicad-cli')
rel = os.path.join(PASTA, 'drc.json')
subprocess.run([cli, 'pcb', 'drc', '--severity-all', '--refill-zones', '--save-board', '--format', 'json', '-o', rel, ARQUIVO], capture_output=True)
with open(rel, encoding='utf-8') as f:
    r = json.load(f)
tipos = {}
for v in r['violations'] + r['unconnected_items']:
    tipos.setdefault((v['severity'], v['type']), []).append(v)
for (grav, tipo), vs in sorted(tipos.items()):
    print('  DRC %s %s: %d' % (grav, tipo, len(vs)))
    for v in vs[:6]:
        print('     ', '; '.join('%s (%.1f, %.1f)' % (i['description'][:60], i['pos']['x'] - O, i['pos']['y'] - O)
                                 for i in v['items']))
trilhas = [t for t in placa.GetTracks() if t.GetClass() != 'PCB_VIA']
print('%d trechos, %d vias (%d de costura), %.0f mm por baixo; DRC: %s'
      % (len(trilhas), len(placa.GetTracks()) - len(trilhas), costura,
         sum(pcbnew.ToMM(t.GetLength()) for t in trilhas if t.GetLayer() == B),
         'sem violações' if not tipos else 'COM VIOLAÇÕES'))
sys.exit(bool(tipos))
