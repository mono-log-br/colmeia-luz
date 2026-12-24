"""Queda de tensão e densidade de corrente no cobre da placa flexível, com todos os canais no limite de 2 A.
Roda com o Python do KiCad, depois do rotear.py. Uso: python queda.py

Malha de 0,25 mm sobre as áreas, trilhas e ilhas de cada rede, cobre de 35 um (0,5 mohm por quadrado) a 20 graus;
vias de 1 mohm. Não conta o Q1, as chaves nem os bornes. É o ../minima/queda.py com as redes desta placa.
"""
import os
import sys

import numpy as np
import pcbnew

PASTA = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'placa')
O, P, POR_QUADRADO, CORRENTE = 50.0, 0.25, 0.5e-3, 2.0
NX, NY = round(88 / P), round(52 / P)
placa = pcbnew.LoadBoard(os.path.join(PASTA, 'colmeia.kicad_pcb'))
CAMADAS = (pcbnew.F_Cu, pcbnew.B_Cu)
ilhas = {f.GetReference() + '.' + p.GetNumber(): [] for f in placa.GetFootprints() for p in f.Pads()}
for f in placa.GetFootprints():
    for p in f.Pads():
        ilhas[f.GetReference() + '.' + p.GetNumber()].append(p)


def cobre(rede):
    m = np.zeros((2, NX, NY), bool)
    for k, camada in enumerate(CAMADAS):
        s = pcbnew.SHAPE_POLY_SET()
        for z in placa.Zones():
            if not z.GetIsRuleArea() and z.GetNetname() == rede and z.IsOnLayer(camada):
                s.Append(z.GetFilledPolysList(camada))
        for t in placa.GetTracks():
            if t.GetNetname() == rede and t.IsOnLayer(camada):
                t.TransformShapeToPolygon(s, camada, 0, 5000, pcbnew.ERROR_INSIDE)
        for lista in ilhas.values():
            for p in lista:
                if p.GetNetname() == rede and p.IsOnLayer(camada):
                    p.TransformShapeToPolygon(s, camada, 0, 5000, pcbnew.ERROR_INSIDE)
        for i in range(NX):
            for j in range(NY):
                m[k, i, j] = s.Contains(pcbnew.VECTOR2I(pcbnew.FromMM(O + (i + .5) * P), pcbnew.FromMM(O + (j + .5) * P)))
    return m


def celulas(nome):
    r = []
    for p in ilhas[nome]:
        c = p.GetBoundingBox()
        a, b = [int((pcbnew.ToMM(v) - O) / P) for v in (c.GetLeft(), c.GetTop())], \
               [int((pcbnew.ToMM(v) - O) / P) for v in (c.GetRight(), c.GetBottom())]
        for k, cam in enumerate(CAMADAS):
            if p.IsOnLayer(cam):
                r += [(k, i, j) for i in range(a[0], b[0] + 1) for j in range(a[1], b[1] + 1)]
    return tuple(np.array(r).T)


def resolver(rede, fonte, cargas):
    m = cobre(rede)
    n = m.sum()
    g = 1 / POR_QUADRADO
    gx = g * (m[:, 1:] & m[:, :-1])
    gy = g * (m[:, :, 1:] & m[:, :, :-1])
    gz = np.zeros((NX, NY))
    for t in placa.GetTracks():
        if t.GetClass() == 'PCB_VIA' and t.GetNetname() == rede:
            c = t.GetPosition()
            gz[int((pcbnew.ToMM(c.x) - O) / P), int((pcbnew.ToMM(c.y) - O) / P)] = 1000
    for lista in ilhas.values():
        for p in lista:
            if p.GetNetname() == rede and p.GetDrillSize().x and p.IsOnLayer(pcbnew.B_Cu):
                c = p.GetPosition()
                gz[int((pcbnew.ToMM(c.x) - O) / P), int((pcbnew.ToMM(c.y) - O) / P)] = 2000
    gz = gz * (m[0] & m[1])
    fixo = np.zeros_like(m)
    fixo[celulas(fonte)] = True
    fixo &= m
    corrente = np.zeros(m.shape)
    for nome, valor in cargas.items():
        c = np.zeros_like(m)
        c[celulas(nome)] = True
        c &= m
        corrente[c] += valor / c.sum()

    def A(v):
        r = np.zeros_like(v)
        d = gx * (v[:, 1:] - v[:, :-1]); r[:, 1:] += d; r[:, :-1] -= d
        d = gy * (v[:, :, 1:] - v[:, :, :-1]); r[:, :, 1:] += d; r[:, :, :-1] -= d
        d = gz * (v[1] - v[0]); r[1] += d; r[0] -= d
        return np.where(fixo | ~m, v, r)

    diag = np.ones(m.shape)
    s = np.zeros(m.shape)
    s[:, 1:] += gx; s[:, :-1] += gx; s[:, :, 1:] += gy; s[:, :, :-1] += gy; s += gz
    diag = np.where(fixo | ~m | (s == 0), 1, s)
    b = np.where(fixo | ~m, 0, corrente)
    v = np.zeros(m.shape)                       # gradiente conjugado; v = queda desde a fonte
    r = b - A(v); z = r / diag; p = z.copy(); rz = (r * z).sum()
    for _ in range(20000):
        Ap = np.where(fixo, 0, A(p))
        a = rz / (p * Ap).sum()
        v += a * p; r -= a * Ap
        if abs(r).max() < 1e-7:
            break
        z = r / diag; novo = (r * z).sum(); p = z + novo / rz * p; rz = novo
    ix = np.abs(gx * (v[:, 1:] - v[:, :-1])) / P
    iy = np.abs(gy * (v[:, :, 1:] - v[:, :, :-1])) / P
    pico = max(np.percentile(ix[gx > 0], 99.9), np.percentile(iy[gy > 0], 99.9))
    perda = (v * b).sum()
    quedas = {nome: v[celulas(nome)].max() * 1000 for nome in cargas}
    print('%-12s perda %.2f W, pico de %.1f A/mm de largura; queda:' % (rede, perda, pico),
          ', '.join('%s %.0f mV' % q for q in quedas.items()))


total = 4 * CORRENTE
resolver('ENTRADA', 'J1.1', {'Q1.2': total})
resolver('VFITA', 'Q1.3', {'U%d.1' % (11 + k): CORRENTE for k in range(4)})
for k in range(4):
    resolver('FITAV_%d' % (k + 1), 'U%d.7' % (11 + k), {'J%d.1' % (k + 2): CORRENTE})
resolver('GND', 'J1.2', {'J%d.3' % (k + 2): CORRENTE for k in range(4)})
