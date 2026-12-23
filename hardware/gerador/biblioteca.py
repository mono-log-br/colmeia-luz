"""Gera a biblioteca de um projeto: símbolos (colmeia.kicad_sym), footprints (colmeia.pretty) e caixas 3D (modelos/).

Medidas, em mm:
  - ESP32-C6-MINI-1U (datasheet v1.5, figura 11-2): corpo 13,2 x 12,5, sem a ponta da antena do MINI-1; 48 ilhas de
    0,8 x 0,4 com passo 0,8, quatro cantos de 0,7 e nove ilhas de GND de 1,45 no meio;
  - WIZ850io (desenho do fabricante): placa 23 x 25; duas fileiras de 6 pinos, a 20,32 uma da outra, passo 2,54; o
    primeiro pino a 6,4 da borda do RJ45, que passa 2,7 dela;
  - porta-fusível Littelfuse 01530008 (desenho do fabricante, em polegadas): corpo 17,3 x 7,6 x 12,9 de altura; pinos
    em diagonal, a 3,81 e 1,73 do centro, furo de 1,27; trava de 3,78 no centro;
  - borne Kefa KF142R-5.08 (desenho do fabricante): P x 5,08 + 2,54 de largura, 14,2 de fundo com a tecla, 13,7 de
    altura; duas fileiras de pinos por via, a 7,62, a primeira a 1,8 da borda de trás; furo de 1,4; primeira via a 3,25
    da ponta;
  - Waveshare ESP32-C6-LCD-1.47 (desenho do fabricante): 36,37 x 20,32; fileiras a 17,78, passo 2,54, e o pino mais
    perto da USB a 11,31 da borda dela. O desenho mostra a face das PEÇAS; aqui é a face da tela, que fica para cima.
"""
import os


def gravar(pasta, nome, texto):
    caminho = os.path.join(pasta, nome)
    os.makedirs(os.path.dirname(caminho), exist_ok=True)
    with open(caminho, 'w', encoding='utf-8', newline='\n') as f:
        f.write(texto)


# ---------------------------------------------------------------- símbolos
LETRA = '(effects (font (size 1.27 1.27)))'


def simbolo(nome, ref, footprint, datasheet, descricao, caixa, pinos):
    """caixa = (x0, y_cima, x1, y_baixo); pinos = (número, nome, tipo, x, y, ângulo), com y para cima."""
    x0, y0, x1, y1 = caixa
    s = '\t(symbol "%s"\n\t\t(pin_names (offset 1.016)) (exclude_from_sim no) (in_bom yes) (on_board yes)\n' % nome
    for k, v, y, oculto in (('Reference', ref, y0 + 3.81, ''), ('Value', nome, y1 - 3.81, ''),
                            ('Footprint', footprint, 0, '(hide yes) '), ('Datasheet', datasheet, 0, '(hide yes) '),
                            ('Description', descricao, 0, '(hide yes) ')):
        s += '\t\t(property "%s" "%s" (at 0 %g 0) %s%s)\n' % (k, v, y, oculto, LETRA)
    s += ('\t\t(symbol "%s_0_1"\n\t\t\t(rectangle (start %g %g) (end %g %g) (stroke (width 0.254) (type default)) '
          '(fill (type background)))\n\t\t)\n\t\t(symbol "%s_1_1"\n' % (nome, x0, y0, x1, y1, nome))
    for num, rotulo, tipo, x, y, ang in pinos:
        s += ('\t\t\t(pin %s line (at %g %g %g) (length 2.54) (name "%s" %s) (number "%s" %s))\n'
              % (tipo, x, y, ang, rotulo, LETRA, num, LETRA))
    return s + '\t\t)\n\t)\n'


def esquerda(lista, y, passo=2.54, x=-10.16):
    return [(n, r, t, x, y - passo * k, 0) for k, (n, r, t) in enumerate(lista)]


def direita(lista, y, passo=2.54, x=10.16):
    return [(n, r, t, x, y - passo * k, 180) for k, (n, r, t) in enumerate(lista)]


def simbolo_wiz850io():
    wiz = esquerda([('1', 'GND', 'power_in'), ('2', 'GND', 'power_in'), ('3', 'MOSI', 'input'), ('4', 'SCLK', 'input'),
                    ('5', 'SCNn', 'input'), ('6', 'INTn', 'output')], 5.08)
    wiz += direita([('7', 'GND', 'power_in'), ('8', '3V3', 'power_in'), ('9', '3V3', 'power_in'),
                    ('10', 'NC', 'no_connect'), ('11', 'RSTn', 'input'), ('12', 'MISO', 'tri_state')], 5.08)
    return simbolo('WIZ850io', 'U', 'colmeia:WIZ850io', 'https://docs.wiznet.io/Product/ioModule/WIZ850io',
                   'Módulo de rede cabeada W5500 com RJ45; pinos 1 a 6 = J1, 7 a 12 = J2',
                   (-7.62, 7.62, 7.62, -10.16), wiz)


def simbolo_waveshare():
    # numeração do esquema do fabricante (U2)
    io = 'bidirectional'
    modulo = esquerda([('10', '5V', 'power_in'), ('11', 'GND', 'power_in'), ('12', '3V3', 'power_out')]
                      + [(str(13 + k), 'IO%d' % k, io) for k in range(6)], 10.16)
    modulo += direita([('9', 'TXD', io), ('8', 'RXD', io), ('7', 'IO13', io), ('6', 'IO12', io), ('5', 'IO23', io),
                       ('4', 'IO20', io), ('3', 'IO19', io), ('2', 'IO18', io), ('1', 'IO9/BOOT', io)], 10.16)
    return simbolo('ESP32-C6-LCD-1.47', 'U', 'colmeia:Waveshare_ESP32-C6-LCD-1.47',
                   'https://docs.waveshare.com/ESP32-C6-LCD-1.47',
                   'Placa Waveshare com ESP32-C6 e tela de 1,47 polegada', (-7.62, 12.7, 7.62, -12.7), modulo)


def simbolo_sy6280():
    return simbolo('SY6280', 'U', 'Package_TO_SOT_SMD:SOT-23-5', 'https://www.lcsc.com/product-detail/C55136.html',
                   'Chave de 5 V com limite de corrente ajustável até 2 A; religa sozinha', (-7.62, 5.08, 7.62, -5.08),
                   esquerda([('5', 'IN', 'power_in'), ('4', 'EN', 'input'), ('2', 'GND', 'power_in')], 2.54)
                   + direita([('1', 'OUT', 'power_out'), ('3', 'ISET', 'passive')], 2.54, 5.08))


def simbolo_74ahct245():
    # só de A para B (DIR em alto); o símbolo do KiCad é bidirecional e o ERC reclama das entradas sem uso no GND
    return simbolo('74AHCT245_A_para_B', 'U', 'Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm',
                   'https://www.lcsc.com/product-detail/C554616.html', 'Oito buffers, usado só de A para B',
                   (-7.62, 12.7, 7.62, -15.24),
                   esquerda([(str(2 + k), 'A%d' % k, 'input') for k in range(8)]
                            + [('1', 'DIR', 'input'), ('19', '~{OE}', 'input')], 10.16)
                   + direita([(str(18 - k), 'B%d' % k, 'tri_state') for k in range(8)]
                             + [('20', 'VCC', 'power_in'), ('10', 'GND', 'power_in')], 10.16))


def simbolo_tps2595():
    return simbolo('TPS2595x1', 'U', 'Package_SON:Texas_DSG0008A_WSON-8-1EP_2x2mm_P0.5mm_EP0.9x1.6mm',
                   'https://www.ti.com/lit/gpn/TPS2595',
                   'Fusível eletrônico de 0,5 a 4 A; religa sozinho', (-7.62, 7.62, 7.62, -7.62),
                   esquerda([('3', 'IN', 'power_in'), ('4', 'IN', 'passive'), ('2', 'EN/UVLO', 'input'),
                             ('8', 'GND', 'power_in'), ('9', 'PAD', 'passive')], 5.08)
                   + direita([('5', 'OUT', 'power_out'), ('6', '~{FLT}', 'open_collector'), ('7', 'ILM', 'passive'),
                              ('1', 'dVdt', 'passive')], 5.08))


def simbolo_mx26631():
    return simbolo('MX26631S', 'U', 'Package_SO:SOIC-8_3.9x4.9mm_P1.27mm',
                   'https://www.lcsc.com/product-detail/C34376142.html',
                   'Fusível eletrônico de 4,5 a 40 V, limite ajustável de 0,6 a 3 A; religa sozinho',
                   (-7.62, 7.62, 7.62, -7.62),
                   esquerda([('1', 'IN', 'power_in'), ('2', 'IN', 'passive'), ('4', 'UVLO', 'input'),
                             ('3', 'GND', 'power_in')], 5.08)
                   + direita([('7', 'OUT', 'power_out'), ('8', 'OUT', 'passive'), ('6', 'ILIM', 'passive'),
                              ('5', '~{SHDN}', 'input')], 5.08))


def simbolo_ap63205():
    return simbolo('AP63205', 'U', 'Package_TO_SOT_SMD:TSOT-23-6', 'https://www.lcsc.com/product-detail/C2071056.html',
                   'Conversor abaixador de 3,8 a 32 V para 5 V fixos, 2 A; com a entrada em 5 V só deixa passar',
                   (-7.62, 5.08, 7.62, -5.08),
                   esquerda([('3', 'VIN', 'power_in'), ('2', 'EN', 'input'), ('4', 'GND', 'power_in')], 2.54)
                   + direita([('5', 'SW', 'passive'), ('6', 'BST', 'passive'), ('1', 'FB', 'input')], 2.54))


# ---------------------------------------------------------------- footprints (y para baixo)
def retangulo(x0, y0, x1, y1, camada, w):
    return ('\t(fp_rect (start %g %g) (end %g %g) (stroke (width %g) (type solid)) (fill no) (layer "%s"))\n'
            % (x0, y0, x1, y1, w, camada))


def ilha(num, x, y, d, furo, forma='circle'):
    return ('\t(pad "%s" thru_hole %s (at %g %g) (size %g %g) (drill %g) (layers "*.Cu" "*.Mask"))\n'
            % (num, forma, x, y, d, d, furo))


def ilha_smd(num, x, y, l, a):
    return ('\t(pad "%s" smd rect (at %g %g) (size %g %g) (layers "F.Cu" "F.Paste" "F.Mask"))\n' % (num, x, y, l, a))


def footprint(nome, descricao, corpo, tipo, itens, modelo='', ocupa=None):
    letra = '(effects (font (size 1 1) (thickness 0.15)))'
    x0, y0, x1, y1 = corpo
    xm = (x0 + x1) / 2
    # ocupa: retângulos que tocam a placa, quando o corpo fica suspenso e cabe peça embaixo
    itens += retangulo(x0, y0, x1, y1, 'F.Fab', 0.1)
    for r in ocupa or [(x0 - 0.8, y0 - 0.3, x1 + 0.8, y1 + 0.3)]:
        itens += retangulo(*r, 'F.CrtYd', 0.05)
    if modelo:
        itens += ('\t(model "${KIPRJMOD}/modelos/%s.wrl" (offset (xyz 0 0 0)) (scale (xyz 1 1 1)) (rotate (xyz 0 0 0)))\n'
                  % modelo)
    return ('(footprint "%s"\n\t(version 20241229)\n\t(generator "colmeia-luz")\n\t(layer "F.Cu")\n\t(descr "%s")\n'
            '\t(property "Reference" "REF**" (at %g %g 0) (layer "F.Fab") %s)\n'
            '\t(property "Value" "%s" (at %g %g 0) (layer "F.Fab") %s)\n\t(attr %s)\n%s)\n'
            % (nome, descricao, xm, y0 + 3, letra, nome, xm, y0 + 5, letra, tipo, itens))


def esp32():
    itens = ''
    for k in range(11):
        itens += ilha_smd(str(1 + k), -5.9, -4 + 0.8 * k, 0.8, 0.4) + ilha_smd(str(35 - k), 5.9, -4 + 0.8 * k, 0.8, 0.4)
    for k in range(13):
        itens += ilha_smd(str(12 + k), -4.8 + 0.8 * k, 4.9, 0.4, 0.8)
        itens += ilha_smd(str(48 - k), -4.8 + 0.8 * k, -4.9, 0.4, 0.8)
    for x in (-1.975, 0, 1.975):
        for y in (-1.975, 0, 1.975):
            itens += ilha_smd('49', x, y, 1.45, 1.45)
    for num, x, y in ((50, 1, -1), (51, 1, 1), (52, -1, 1), (53, -1, -1)):
        itens += ilha_smd(str(num), 5.95 * x, 4.95 * y, 0.7, 0.7)
    return footprint('ESP32-C6-MINI-1U', 'Espressif ESP32-C6-MINI-1U, 13,2 x 12,5 mm, conector W.FL',
                     (-6.6, -6.9, 6.6, 5.6), 'smd', itens)


def wiz850io():
    # visto por cima, RJ45 para cima; origem no pino 1 (J1.1)
    itens = ''
    for k in range(6):
        itens += ilha(str(1 + k), 0, 2.54 * k, 1.7, 1.0, 'rect' if k == 0 else 'circle')
        itens += ilha(str(7 + k), 20.32, 2.54 * k, 1.7, 1.0)
    itens += retangulo(2.11, -9.1, 18.21, 13.2, 'F.Fab', 0.1)
    return footprint('WIZ850io', 'WIZnet WIZ850io em duas barras de 6 pinos, RJ45 para cima',
                     (-1.34, -6.4, 21.66, 18.6), 'through_hole', itens)


def porta_fusivel():
    # visto pelo lado em que o fusível entra; origem no centro
    itens = ilha('1', -3.81, -1.73, 2.4, 1.27) + ilha('2', 3.81, 1.73, 2.4, 1.27)
    itens += '\t(pad "" np_thru_hole circle (at 0 0) (size 3.78 3.78) (drill 3.78) (layers "*.Cu" "*.Mask"))\n'
    return footprint('PortaFusivelMini_Littelfuse_01530008', 'Porta-fusível de carro mini, em pé',
                     (-8.64, -3.81, 8.64, 3.81), 'through_hole', itens)


def borne(vias, modelo=False):
    # visto por cima, os fios entram por baixo; origem na via 1, fileira de trás
    itens = ''
    for k in range(vias):
        for y in (0, 7.62):
            itens += ilha(str(k + 1), 5.08 * k, y, 2.4, 1.4, 'rect' if k == 0 and y == 0 else 'circle')
    return footprint('KF142R-5.08-%dP' % vias, 'Kefa KF142R-5.08, borne de mola com tecla, %d vias' % vias,
                     (-3.25, -1.8, 5.08 * vias - 0.71, 12.4), 'through_hole', itens, 'borne%d' % vias if modelo else '',
                     [(-3.35, -2.1, 5.08 * vias - 0.61, 12.7)])       # ficam lado a lado: 0,1 mm de cada lado


MOD_X0, MOD_Y0, MOD_L, MOD_A = -11.31, -1.27, 36.37, 20.32       # Waveshare; origem no pino 10 (5V)


def waveshare():
    itens = ''
    for k in range(9):
        itens += ilha(str(10 + k), 2.54 * k, 0, 1.7, 1.0, 'rect' if k == 0 else 'circle')
        itens += ilha(str(9 - k), 2.54 * k, 17.78, 1.7, 1.0)
    return footprint('Waveshare_ESP32-C6-LCD-1.47',
                     'Waveshare ESP32-C6-LCD-1.47 em 2 soquetes 1x9, tela para cima, USB para a esquerda',
                     (MOD_X0, MOD_Y0, MOD_X0 + MOD_L, MOD_Y0 + MOD_A), 'through_hole', itens, 'waveshare',
                     [(-1.6, y - 1.6, 21.9, y + 1.6) for y in (0, 17.78)])


# ---------------------------------------------------------------- caixas 3D (VRML; 1 unidade = 2,54 mm, y para cima)
def caixa3d(x0, y0, z0, x1, y1, z1, cor):
    c = [v / 2.54 for v in ((x0 + x1) / 2, -(y0 + y1) / 2, (z0 + z1) / 2)]
    t = [v / 2.54 for v in (x1 - x0, y1 - y0, z1 - z0)]
    return ('Transform { translation %.4f %.4f %.4f children [ Shape { appearance Appearance { material Material '
            '{ diffuseColor %s } } geometry Box { size %.4f %.4f %.4f } } ] }\n' % (*c, cor, *t))


def modelo_borne(vias):
    x0, x1 = -3.25, 5.08 * vias - 0.71
    s = '#VRML V2.0 utf8\n' + caixa3d(x0, -1.8, 0, x1, 9.5, 11.5, '0.25 0.55 0.27') + caixa3d(x0, 9.5, 0, x1, 12.4, 8,
                                                                                              '0.25 0.55 0.27')
    for k in range(vias):
        s += caixa3d(5.08 * k - 2.2, 8.5, 9.5, 5.08 * k + 2.2, 12.4, 13.7, '0.85 0.42 0.08')
        s += caixa3d(5.08 * k - 1.5, 12.3, 3, 5.08 * k + 1.5, 12.5, 6, '0.03 0.03 0.03')
    return s


def modelo_waveshare():
    x0, y0, z = MOD_X0, MOD_Y0, 11.0        # soquete de 8,5 mm + o espaçador do pino, de 2,5 mm
    s = '#VRML V2.0 utf8\n'
    for y in (-1.25, 16.53):
        s += caixa3d(-1.27, y, 0, 21.6, y + 2.5, 8.5, '0.08 0.08 0.08') + caixa3d(-1.27, y, 8.5, 21.6, y + 2.5, z,
                                                                                 '0.15 0.15 0.15')
    return (s + caixa3d(x0, y0, z, x0 + MOD_L, y0 + MOD_A, z + 1.6, '0.05 0.05 0.06')
            + caixa3d(x0 - 0.9, 4.4, z - 3.2, x0 + 6.4, 13.4, z, '0.75 0.75 0.75')
            + caixa3d(x0 + 0.3, y0 + 0.3, z + 1.6, x0 + MOD_L - 0.3, y0 + MOD_A - 0.3, z + 3.2, '0.10 0.25 0.55'))


SIMBOLOS = {'WIZ850io': simbolo_wiz850io, 'ESP32-C6-LCD-1.47': simbolo_waveshare, 'SY6280': simbolo_sy6280,
            '74AHCT245_A_para_B': simbolo_74ahct245, 'TPS2595x1': simbolo_tps2595,
            'MX26631S': simbolo_mx26631, 'AP63205': simbolo_ap63205}
FOOTPRINTS = {'ESP32-C6-MINI-1U': esp32, 'WIZ850io': wiz850io,
              'PortaFusivelMini_Littelfuse_01530008': porta_fusivel, 'Waveshare_ESP32-C6-LCD-1.47': waveshare}


def gerar(pecas, pasta, modelos=False):
    """Grava na pasta do projeto só o que as peças dele usam; modelos=True liga as caixas 3D aos footprints."""
    usados = sorted({p['simbolo'].split(':')[1] for p in pecas if p['simbolo'].startswith('colmeia:')})
    gravar(pasta, 'colmeia.kicad_sym', '(kicad_symbol_lib\n\t(version 20241209)\n\t(generator "colmeia-luz")\n'
           '\t(generator_version "9.0")\n' + ''.join(SIMBOLOS[s]() for s in usados) + ')\n')
    for nome in sorted({p['footprint'].split(':')[1] for p in pecas if p['footprint'].startswith('colmeia:')}):
        if nome.startswith('KF142R-5.08-'):
            vias = int(nome[len('KF142R-5.08-'):-1])
            texto = borne(vias, modelos)
            if modelos:
                gravar(pasta, 'modelos/borne%d.wrl' % vias, modelo_borne(vias))
        else:
            texto = FOOTPRINTS[nome]()
            if modelos and nome.startswith('Waveshare'):
                gravar(pasta, 'modelos/waveshare.wrl', modelo_waveshare())
        gravar(pasta, 'colmeia.pretty/%s.kicad_mod' % nome, texto)
    for tipo, uri in (('sym', 'colmeia.kicad_sym'), ('fp', 'colmeia.pretty')):
        gravar(pasta, tipo + '-lib-table', '(%s_lib_table\n  (version 7)\n  (lib (name "colmeia")(type "KiCad")(uri '
               '"${KIPRJMOD}/%s")(options "")(descr "Biblioteca da placa da colmeia"))\n)\n' % (tipo, uri))
