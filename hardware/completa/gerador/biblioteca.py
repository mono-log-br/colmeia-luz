"""Gera a biblioteca do projeto: símbolos (colmeia.kicad_sym) e footprints (colmeia.pretty).

Medidas, em mm:
  - ESP32-C6-MINI-1U (datasheet v1.5, figura 11-2): corpo 13,2 x 12,5, sem a ponta da antena do MINI-1; 48 ilhas de
    0,8 x 0,4 com passo 0,8, quatro cantos de 0,7 e nove ilhas de GND de 1,45 no meio;
  - WIZ850io (desenho do fabricante): placa 23 x 25; duas fileiras de 6 pinos, a 20,32 uma da outra, passo 2,54; o
    primeiro pino a 6,4 da borda do RJ45, que passa 2,7 dela;
  - porta-fusível Littelfuse 01530008 (desenho do fabricante, em polegadas): corpo 17,3 x 7,6 x 12,9 de altura; pinos
    em diagonal, a 3,81 e 1,73 do centro, furo de 1,27; trava de 3,78 no centro;
  - borne Kefa KF142R-5.08 (desenho do fabricante): P x 5,08 + 2,54 de largura, 14,2 de fundo com a tecla, 13,7 de
    altura; duas fileiras de pinos por via, a 7,62, a primeira a 1,8 da borda de trás; furo de 1,4; primeira via a 3,25
    da ponta.
"""
import os

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.join(AQUI, '..')


def gravar(nome, texto):
    caminho = os.path.join(RAIZ, nome)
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


def simbolos():
    wiz = esquerda([('1', 'GND', 'power_in'), ('2', 'GND', 'power_in'), ('3', 'MOSI', 'input'), ('4', 'SCLK', 'input'),
                    ('5', 'SCNn', 'input'), ('6', 'INTn', 'output')], 5.08)
    wiz += direita([('7', 'GND', 'power_in'), ('8', '3V3', 'power_in'), ('9', '3V3', 'power_in'),
                    ('10', 'NC', 'no_connect'), ('11', 'RSTn', 'input'), ('12', 'MISO', 'tri_state')], 5.08)
    return ('(kicad_symbol_lib\n\t(version 20241209)\n\t(generator "colmeia-luz")\n\t(generator_version "9.0")\n'
            + simbolo('WIZ850io', 'U', 'colmeia:WIZ850io', 'https://docs.wiznet.io/Product/ioModule/WIZ850io',
                      'Módulo de rede cabeada W5500 com RJ45; pinos 1 a 6 = J1, 7 a 12 = J2',
                      (-7.62, 7.62, 7.62, -10.16), wiz)
            + ')\n')


# ---------------------------------------------------------------- footprints (y para baixo)
def retangulo(x0, y0, x1, y1, camada, w):
    return ('\t(fp_rect (start %g %g) (end %g %g) (stroke (width %g) (type solid)) (fill no) (layer "%s"))\n'
            % (x0, y0, x1, y1, w, camada))


def ilha(num, x, y, d, furo, forma='circle'):
    return ('\t(pad "%s" thru_hole %s (at %g %g) (size %g %g) (drill %g) (layers "*.Cu" "*.Mask"))\n'
            % (num, forma, x, y, d, d, furo))


def ilha_smd(num, x, y, l, a):
    return ('\t(pad "%s" smd rect (at %g %g) (size %g %g) (layers "F.Cu" "F.Paste" "F.Mask"))\n' % (num, x, y, l, a))


def footprint(nome, descricao, corpo, tipo, itens):
    letra = '(effects (font (size 1 1) (thickness 0.15)))'
    x0, y0, x1, y1 = corpo
    xm = (x0 + x1) / 2
    itens += retangulo(x0, y0, x1, y1, 'F.Fab', 0.1) + retangulo(x0 - 0.8, y0 - 0.3, x1 + 0.8, y1 + 0.3, 'F.CrtYd', 0.05)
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


def borne(vias):
    # visto por cima, os fios entram por baixo; origem na via 1, fileira de trás
    itens = ''
    for k in range(vias):
        for y in (0, 7.62):
            itens += ilha(str(k + 1), 5.08 * k, y, 2.4, 1.4, 'rect' if k == 0 and y == 0 else 'circle')
    return footprint('KF142R-5.08-%dP' % vias, 'Kefa KF142R-5.08, borne de mola com tecla, %d vias' % vias,
                     (-3.25, -1.8, 5.08 * vias - 0.71, 12.4), 'through_hole', itens)


def gerar():
    gravar('colmeia.kicad_sym', simbolos())
    gravar('colmeia.pretty/ESP32-C6-MINI-1U.kicad_mod', esp32())
    gravar('colmeia.pretty/WIZ850io.kicad_mod', wiz850io())
    gravar('colmeia.pretty/PortaFusivelMini_Littelfuse_01530008.kicad_mod', porta_fusivel())
    for vias in (2, 6):
        gravar('colmeia.pretty/KF142R-5.08-%dP.kicad_mod' % vias, borne(vias))
    for tipo, uri in (('sym', 'colmeia.kicad_sym'), ('fp', 'colmeia.pretty')):
        gravar(tipo + '-lib-table', '(%s_lib_table\n  (version 7)\n  (lib (name "colmeia")(type "KiCad")(uri '
               '"${KIPRJMOD}/%s")(options "")(descr "Biblioteca da placa da colmeia"))\n)\n' % (tipo, uri))
    print('ok: biblioteca')


if __name__ == '__main__':
    gerar()
