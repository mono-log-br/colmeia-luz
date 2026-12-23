"""Placa flexível da colmeia: a placa mínima de 4 canais, mas com entrada de 5 V a 24 V. A fita recebe a tensão da
fonte, então a fonte tem de ser da tensão da fita.

  - Entrada com proteção contra polo invertido (Q1, com a porta presa em 12 V pelo DZ1) e contra surto (D1).
  - Cada canal tem um fusível eletrônico MX26631S, de 4,5 a 40 V, com limite de 2 A: no excesso ele segura a corrente,
    esquenta, desliga e tenta de novo a cada segundo. Um curto num canal não derruba os outros.
  - O U3 tira 5 V da entrada para a controladora e o conversor de nível. Com a entrada em 5 V ele só deixa passar.
  - O resto é igual à placa mínima: 74AHCT245 para os dados (5 V serve para fitas de 5, 12 e 24 V), controladora
    alimentada antes das chaves pelo D2, e os mesmos GPIOs.

Tamanho, furos, bornes e controladora ficam no lugar da placa mínima, para servir a mesma caixa.

Campos de cada peça: ver completa/projeto.py. Códigos LCSC conferidos no catálogo da JLCPCB em 22/12/2026.
"""

R0805 = 'Resistor_SMD:R_0805_2012Metric'
C0805 = 'Capacitor_SMD:C_0805_2012Metric'
C1206 = 'Capacitor_SMD:C_1206_3216Metric'
SMA = 'Diode_SMD:D_SMA'
BORNE = 'Borne de mola com tecla, passo 5,08 mm, 15 A, fio de até 1,5 mm2: abre com o dedo'
LCSC_R = {'10k': 'C17414', '330': 'C17630', '4k7': 'C17673', '20k': 'C4328'}
# valor: (footprint, código). Os de 50 V vão na tensão da fita; os de 25 V, só nos 5 V
CERAMICOS = {'10uF 50V': (C1206, 'C13585'), '10uF': (C0805, 'C15850'), '22uF': (C0805, 'C45783'),
             '100nF': (C0805, 'C49678')}
LIMITE_A = 2.0

# GPIO de cada canal, e o pino dele no módulo (numeração do fabricante)
PINO_DO_GPIO = {2: '15', 3: '16', 4: '17', 5: '18'}
CANAIS = [('FRENTE 1', 2), ('FRENTE 2', 4), ('TRÁS 1', 3), ('TRÁS 2', 5)]


def pecas():
    lista = []

    def peca(ref, simbolo, valor, footprint, pinos, modelo='', descricao='', grupo='', lcsc='', montagem='fabrica'):
        lista.append(dict(ref=ref, simbolo=simbolo, valor=valor, footprint=footprint, pinos=pinos, modelo=modelo,
                          descricao=descricao, grupo=grupo, lcsc=lcsc, montagem=montagem))

    def resistor(ref, valor, a, b, descricao, grupo):
        peca(ref, 'Device:R', valor, R0805, {'1': a, '2': b}, '', descricao, grupo, LCSC_R[valor])

    def ceramico(ref, valor, a, descricao, grupo, b='GND'):
        peca(ref, 'Device:C', valor, CERAMICOS[valor][0], {'1': a, '2': b}, '', descricao, grupo, CERAMICOS[valor][1])

    def borne(ref, nome, vias, pinos, grupo):
        peca(ref, 'Connector_Generic:Conn_01x%02d' % vias, nome, 'colmeia:KF142R-5.08-%dP' % vias, pinos,
             'Kefa KF142R-5.08-%dP' % vias, BORNE, grupo, {2: 'C475144', 3: 'C475145'}[vias], 'mao')

    G = 'Entrada de 5 a 24 V'
    borne('J1', '5-24V', 2, {'1': 'ENTRADA', '2': 'GND'}, G)
    peca('Q1', 'Transistor_FET:Q_PMOS_GDS', 'AOD4185', 'Package_TO_SOT_SMD:TO-252-2',
         {'1': 'PORTA', '2': 'ENTRADA', '3': 'VFITA'}, 'AOD4185',
         'P-MOSFET 40 V, menos de 20 mohm com porta de 4,5 V: protege contra o polo invertido', G, 'C400894')
    resistor('R1', '10k', 'PORTA', 'GND', 'Liga o Q1', G)
    peca('D3', 'Device:D_Zener', 'BZT52C12', 'Diode_SMD:D_SOD-123', {'1': 'VFITA', '2': 'PORTA'}, 'BZT52C12',
         'Zener de 12 V: a porta do Q1 aguenta 20 V, e a entrada vai a 26 V', G, 'C19077410')
    peca('D1', 'Device:D_Zener', 'SMAJ26A', SMA, {'1': 'VFITA', '2': 'GND'}, 'SMAJ26A',
         'Supressor de surto: não conduz até 26 V', G, 'C19077543')
    peca('C1', 'Device:C_Polarized', '470uF 35V', 'Capacitor_THT:CP_Radial_D10.0mm_P5.00mm', {'1': 'VFITA', '2': 'GND'},
         '35PX470MEFC10X12.5', 'Eletrolítico 470 uF 35 V, 10 x 12,5 mm', G, 'C127917', 'mao')

    G = 'Conversor para 5 V'
    peca('U3', 'colmeia:AP63205', 'AP63205', 'Package_TO_SOT_SMD:TSOT-23-6',
         {'3': 'VFITA', '2': 'VFITA', '4': 'GND', '5': 'CHAVE', '6': 'BST', '1': '5V'}, 'AP63205WU-7',
         'Abaixador de 5 V fixos, até 32 V na entrada (35 V no máximo absoluto). Só o AP63205: o AP63203 é de 3,3 V', G,
         'C2071056')
    ceramico('C4', '10uF 50V', 'VFITA', 'Entrada do U3, junto dele', G)
    ceramico('C5', '100nF', 'BST', 'Capacitor de partida do U3', G, 'CHAVE')
    peca('L1', 'Device:L', '4.7uH', 'Inductor_SMD:L_Changjiang_FNR4030S', {'1': 'CHAVE', '2': '5V'}, 'FNR4030S4R7MT',
         'Indutor de 4,7 uH, 2,3 A, 4 x 4 x 3 mm', G, 'C167874')
    ceramico('C6', '22uF', '5V', 'Saída do U3', G)
    ceramico('C7', '22uF', '5V', 'Saída do U3', G)

    G = 'Controladora com tela'
    peca('D2', 'Device:D_Schottky', 'SS34', SMA, {'1': 'VSYS', '2': '5V'}, 'SS34',
         'Schottky 40 V 3 A: a USB alimenta a controladora, nunca o resto da placa', G, 'C8678')
    ceramico('C2', '10uF', 'VSYS', 'Alimentação da controladora', G)
    modulo = {'10': 'VSYS', '11': 'GND'}
    modulo.update({PINO_DO_GPIO[gpio]: 'SAIDA%d' % (k + 1) for k, (_, gpio) in enumerate(CANAIS)})
    peca('U1', 'colmeia:ESP32-C6-LCD-1.47', 'ESP32-C6-LCD-1.47', 'colmeia:Waveshare_ESP32-C6-LCD-1.47', modulo,
         'Waveshare ESP32-C6-LCD-1.47-M (com pinos)',
         'Encaixa em 2 soquetes fêmea 1x9, passo 2,54 mm, altura de 8,5 mm (C46595974)', G, montagem='mao')

    G = 'Conversor de 3,3 V para 5 V'
    buffer = {'1': '5V', '19': 'GND', '20': '5V', '10': 'GND'}     # DIR em alto: de A para B; saída sempre ligada
    for k in range(8):
        usado = k < len(CANAIS)
        buffer[str(2 + k)] = 'SAIDA%d' % (k + 1) if usado else 'GND'
        buffer[str(18 - k)] = 'DADOS%d' % (k + 1) if usado else ''
    peca('U2', 'colmeia:74AHCT245_A_para_B', '74AHCT245', 'Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm', buffer, '74AHCT245PW',
         'Oito buffers de entrada TTL (3,3 V é nível alto) e saída de 5 V. AHCT ou HCT, não HC nem AHC', G, 'C554616')
    ceramico('C3', '100nF', '5V', 'Desacoplamento do U2', G)

    for k, (nome, gpio) in enumerate(CANAIS):
        n = k + 1
        G = 'Canal %d: %s (GPIO%d)' % (n, nome.lower(), gpio)
        v, base = 'FITAV_%d' % n, 10 * n
        ceramico('C%d' % base, '10uF 50V', 'VFITA', 'Entrada da chave', G)
        peca('U%d' % (10 + n), 'colmeia:MX26631S', 'MX26631S', 'Package_SO:SOIC-8_3.9x4.9mm_P1.27mm',
             {'1': 'VFITA', '2': 'VFITA', '3': 'GND', '4': 'VFITA', '5': '', '6': 'LIMITE%d' % n, '7': v, '8': v},
             'MX26631S', 'Fusível eletrônico. UVLO na entrada: no GND ele só ligaria acima de 15 V. SHDN solto: tem '
             'resistor interno e não aguenta mais de 5,5 V', G, 'C34376142')
        resistor('R%d' % base, '20k', 'LIMITE%d' % n, 'GND', 'Limite = 40000/R = 2 A (de 1,6 a 2,4 A). 1%', G)
        ceramico('C%d' % (base + 1), '10uF 50V', v, 'Saída da chave', G)
        resistor('R%d' % (base + 1), '4k7', v, 'LED_%d' % n, 'Corrente do LED: 0,5 mA em 5 V, 4,5 mA em 24 V', G)
        peca('D%d' % base, 'Device:LED', 'verde', 'LED_SMD:LED_0805_2012Metric', {'1': 'GND', '2': 'LED_%d' % n}, '',
             'Aceso = há tensão no borne', G, 'C2297')
        resistor('R%d' % (base + 2), '10k', 'SAIDA%d' % n, 'GND', 'Dado em baixo enquanto o ESP32 liga', G)
        resistor('R%d' % (base + 3), '330', 'DADOS%d' % n, 'DADO%d' % n, 'Em série com o dado', G)
        borne('J%d' % (n + 1), nome, 3, {'1': v, '2': 'DADO%d' % n, '3': 'GND'}, G)
    return lista


PLACAS = [dict(pasta='placa', pecas=pecas(), bandeiras=['VFITA', '5V', 'VSYS', 'GND'], canais=4, modelos=True,
               titulo='colmeia-luz, placa flexível de 4 canais, 5 a 24 V', folha='A2', largura=360)]
