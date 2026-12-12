"""Gera colmeia.kicad_sch a partir de projeto.py.

Cada pino recebe um toco de fio e um rótulo global com o nome da rede; pino sem rede recebe a marca de "sem
conexão". As peças ficam em linhas, uma por grupo.
"""
import math
import os
import uuid

import projeto
import simbolos_kicad
from sexpr import Sym, dump

AQUI = os.path.dirname(os.path.abspath(__file__))
SAIDA = os.path.join(AQUI, '..', 'colmeia.kicad_sch')
PROJECT = 'colmeia'
ROOT = str(uuid.uuid5(uuid.NAMESPACE_URL, 'colmeia-luz-placa-root'))
simbolos_kicad.EXTRA_DIRS.append(os.path.join(AQUI, '..'))   # colmeia.kicad_sym
_n = [0]


def uid():
    _n[0] += 1
    return str(uuid.uuid5(uuid.NAMESPACE_URL, 'colmeia-%d' % _n[0]))


def sym_uuid(ref):
    """UUID fixo por referência: a placa usa o mesmo valor para ligar o footprint ao símbolo."""
    return str(uuid.uuid5(uuid.NAMESPACE_URL, 'colmeia-sym-' + ref))


def S(x):
    return Sym(x)


def font(size=1.27, justify=None, hide=False):
    e = [S('effects'), [S('font'), [S('size'), size, size]]]
    if justify:
        e.append([S('justify')] + [S(j) for j in justify])
    if hide:
        e.append([S('hide'), S('yes')])
    return e


itens, simbolos_usados = [], {}


def add_symbol(ref, lib_id, value, fp, pins, x, y, extra=None):
    if lib_id not in simbolos_usados:
        simbolos_usados[lib_id] = simbolos_kicad.symbol(lib_id)
    pdefs = simbolos_kicad.pins(lib_id)
    ys = [-p[1] for p in pdefs.values()] or [0]
    top, bot = y + min(ys), y + max(ys)
    xt = x + max([2.54] + [p[0] for p in pdefs.values() if p[2] in (90, 270)]) + (2.54 if top < y - 2.54 else 0)
    props = [
        [S('property'), 'Reference', ref, [S('at'), xt, top - 3.81, 0], font(justify=['left'])],
        [S('property'), 'Value', value, [S('at'), xt, bot + 3.81, 0], font(justify=['left'])],
        [S('property'), 'Footprint', fp, [S('at'), x, y, 0], font(hide=True)],
        [S('property'), 'Datasheet', '', [S('at'), x, y, 0], font(hide=True)],
    ]
    for k, v in (extra or {}).items():
        props.append([S('property'), k, v, [S('at'), x, y, 0], font(hide=True)])
    sym = [S('symbol'), [S('lib_id'), lib_id], [S('at'), x, y, 0], [S('unit'), 1],
           [S('exclude_from_sim'), S('no')], [S('in_bom'), S('no' if ref.startswith('#') or 'SolderWire' in fp or 'MountingHole' in fp else 'yes')],
           [S('on_board'), S('no' if ref.startswith('#') else 'yes')], [S('dnp'), S('no')],
           [S('uuid'), sym_uuid(ref)]] + props
    for num in pdefs:
        sym.append([S('pin'), num, [S('uuid'), uid()]])
    sym.append([S('instances'), [S('project'), PROJECT,
                                 [S('path'), '/' + ROOT, [S('reference'), ref], [S('unit'), 1]]]])
    itens.append(sym)
    # tocos e rotulos
    for num, (px, py, ang, name, etype) in pdefs.items():
        X, Y = x + px, y - py
        net = pins.get(num, '')
        if not net:
            itens.append([S('no_connect'), [S('at'), X, Y], [S('uuid'), uid()]])
            continue
        a = math.radians(ang + 180)
        dx, dy = round(math.cos(a)), -round(math.sin(a))
        X2, Y2 = X + 2.54 * dx, Y + 2.54 * dy
        itens.append([S('wire'), [S('pts'), [S('xy'), X, Y], [S('xy'), X2, Y2]],
                      [S('stroke'), [S('width'), 0], [S('type'), S('default')]], [S('uuid'), uid()]])
        lang = {(1, 0): 0, (-1, 0): 180, (0, -1): 90, (0, 1): 270}[(dx, dy)]
        just = ['left'] if lang in (0, 90) else ['right']
        # rotulo global: o nome da rede fica exatamente igual ao da placa (sem prefixo "/")
        itens.append([S('global_label'), net, [S('shape'), S('passive')], [S('at'), X2, Y2, lang],
                      [S('fields_autoplaced'), S('yes')], font(justify=just), [S('uuid'), uid()],
                      [S('property'), 'Intersheetrefs', '${INTERSHEET_REFS}', [S('at'), X2, Y2, 0],
                       font(hide=True)]])


def text(s, x, y, size=2.5):
    itens.append([S('text'), s, [S('exclude_from_sim'), S('no')], [S('at'), x, y, 0],
                  font(size, justify=['left', 'bottom']), [S('uuid'), uid()]])


LARGURA = 530          # largura das linhas de grupos, em mm (a folha é A1 deitada)


def passo(simbolo):
    if simbolo == 'Device:LED':      # rótulo comprido ao lado do conversor
        return 53.34
    return 71.12 if len(simbolos_kicad.pins(simbolo)) > 8 else 43.18


def altura(simbolo):
    ys = [p[1] for p in simbolos_kicad.pins(simbolo).values()]
    return max(abs(v) for v in ys)


def gerar():
    grupos = []
    for p in projeto.PECAS:
        if not grupos or grupos[-1][0] != p['grupo']:
            grupos.append((p['grupo'], []))
        grupos[-1][1].append(p)
    text('colmeia-luz, placa do controlador. Gerado por hardware/placa/gerador; edite projeto.py e gere de novo.',
         20.32, 22.86, 3)
    grupos.append(('Bandeiras de alimentação (ERC)', [
        dict(ref='#FLG0%d' % (i + 1), simbolo='power:PWR_FLAG', valor='PWR_FLAG', footprint='', pinos={'1': rede})
        for i, rede in enumerate(projeto.BANDEIRAS)]))
    # grupos lado a lado enquanto couberem na folha; a altura da linha é a do grupo mais alto
    linhas, largura_linha = [[]], 0
    for nome, pecas in grupos:
        largura = sum(passo(p['simbolo']) for p in pecas) + 25.4
        if linhas[-1] and largura_linha + largura > LARGURA:
            linhas.append([])
            largura_linha = 0
        linhas[-1].append((nome, pecas, largura_linha))
        largura_linha += largura
    y = 35.56
    for linha in linhas:
        meia = math.ceil((max(altura(p['simbolo']) for _, pecas, _ in linha for p in pecas) + 10.16) / 2.54) * 2.54
        for nome, pecas, x0 in linha:
            text(nome, round(20.32 + x0, 2), y)
            x = 45.72 + x0
            for p in pecas:
                extra = {'Modelo': p['modelo'], 'Description': p['descricao'], 'LCSC': p['lcsc'],
                         'Montagem': p['montagem']} if 'modelo' in p else {}
                add_symbol(p['ref'], p['simbolo'], p['valor'], p['footprint'], p['pinos'], round(x, 2),
                           round(y + meia, 2), extra)
                x += passo(p['simbolo'])
        y = round(y + 2 * meia + 10.16, 2)
    folha = [S('kicad_sch'), [S('version'), 20250114], [S('generator'), 'eeschema'],
             [S('generator_version'), '9.0'], [S('uuid'), ROOT], [S('paper'), 'A1'],
             [S('title_block'), [S('title'), 'colmeia-luz: controlador da colmeia'],
              [S('rev'), '1'], [S('company'), 'mono.log']],
             [S('lib_symbols')] + list(simbolos_usados.values())] + itens + [
        [S('sheet_instances'), [S('path'), '/', [S('page'), '1']]], [S('embedded_fonts'), S('no')]]
    with open(SAIDA, 'w', encoding='utf-8', newline='\n') as f:
        f.write(dump(folha) + '\n')
    print('ok: esquemático')


if __name__ == '__main__':
    gerar()
