"""Placa mínima da colmeia: só a placa, com soquete para a controladora pronta com tela (Waveshare ESP32-C6-LCD-1.47, a
do protótipo), o conversor de nível e uma proteção eletrônica de corrente por canal. Em 2, 4 e 8 canais; a escolhida é a de 4, com bornes
WAGO 2601 de alavanca. As outras ficaram no estudo, com bornes KF142R.

  - Entrada de 5 V com proteção contra polo invertido (Q1) e contra surto (D1).
  - Cada canal tem uma chave eletrônica no +5 V. No excesso de corrente ela segura o valor, esquenta, desliga e religa
    sozinha quando esfria: não há fusível para trocar, e um curto num canal não derruba os outros.
      4 e 8 canais: SY6280, até 2 A;
      2 canais: TPS259531, até 4 A, porque um lado inteiro da estante passa por um canal só.
  - Um 74AHCT245 leva os dados de 3,3 V para 5 V. Serve para até oito canais, e custa menos que o 74AHCT125 de quatro.
  - A controladora é alimentada antes das chaves, pelo D2: continua no ar com todos os canais em curto, e a USB dela não
    alimenta as fitas.

O firmware de hoje só gera dado em duas saídas, GPIO2 (frente) e GPIO3 (trás): são sempre o canal 1 de cada lado. Os
outros canais já servem como pontos de alimentação protegidos, com o dado vindo do fim da fita anterior.

Campos de cada peça: ver completa/projeto.py. Código LCSC só onde foi conferido.
"""

R0805 = 'Resistor_SMD:R_0805_2012Metric'
C0805 = 'Capacitor_SMD:C_0805_2012Metric'
SMA = 'Diode_SMD:D_SMA'
BORNE = 'Borne de mola com tecla, passo 5,08 mm, 15 A, fio de até 1,5 mm2: abre com o dedo'
WAGO = ('Borne de alavanca, passo 3,5 mm, 17,5 A (10 A na UL), fio de 0,14 a 1,5 mm2 decapado em 8 a 9 mm')
LCSC_R = {'10k': 'C17414', '330': 'C17630', '1k': 'C17513', '3k6': 'C18359'}

# GPIO de cada canal, e o pino dele no módulo (numeração do fabricante)
PINO_DO_GPIO = {0: '13', 1: '14', 2: '15', 3: '16', 4: '17', 5: '18', 18: '2', 19: '3'}
CANAIS = {
    2: [('FRENTE', 2), ('TRÁS', 3)],
    4: [('FRENTE 1', 2), ('FRENTE 2', 4), ('TRÁS 1', 3), ('TRÁS 2', 5)],
    8: [('FRENTE 1', 2), ('FRENTE 2', 4), ('FRENTE 3', 0), ('FRENTE 4', 18),
        ('TRÁS 1', 3), ('TRÁS 2', 5), ('TRÁS 3', 1), ('TRÁS 4', 19)],
}


def pecas_de(canais):
    lista = []

    def peca(ref, simbolo, valor, footprint, pinos, modelo='', descricao='', grupo='', lcsc='', montagem='fabrica'):
        lista.append(dict(ref=ref, simbolo=simbolo, valor=valor, footprint=footprint, pinos=pinos, modelo=modelo,
                          descricao=descricao, grupo=grupo, lcsc=lcsc, montagem=montagem))

    def resistor(ref, valor, a, b, descricao, grupo):
        peca(ref, 'Device:R', valor, R0805, {'1': a, '2': b}, '', descricao, grupo, LCSC_R.get(valor, ''))

    def ceramico(ref, valor, rede, descricao, grupo):
        peca(ref, 'Device:C', valor, C0805, {'1': rede, '2': 'GND'}, '', descricao, grupo,
             {'10uF': 'C15850', '100nF': 'C49678'}[valor])

    G = 'Entrada de 5 V'
    def borne(ref, nome, vias, pinos, grupo):
        simbolo = 'Connector_Generic:Conn_01x%02d' % vias
        if len(canais) == 4:
            peca(ref, simbolo, nome, 'TerminalBlock_WAGO:TerminalBlock_WAGO_2601-110%d_1x%02d_P3.50mm_Horizontal'
                 % (vias, vias), pinos, 'WAGO 2601-110%d' % vias, WAGO, grupo, {2: 'C7509568', 3: 'C7472698'}[vias], 'mao')
        else:
            peca(ref, simbolo, nome, 'colmeia:KF142R-5.08-%dP' % vias, pinos, 'Kefa KF142R-5.08-%dP' % vias, BORNE, grupo,
                 {2: 'C475144', 3: 'C475145'}[vias], 'mao')

    borne('J1', '5V', 2, {'1': 'ENTRADA_5V', '2': 'GND'}, G)
    peca('Q1', 'Transistor_FET:Q_PMOS_GDS', 'AOD403', 'Package_TO_SOT_SMD:TO-252-2',
         {'1': 'PORTA', '2': 'ENTRADA_5V', '3': '5V'}, 'AOD403',
         'P-MOSFET 30 V, 11,5 mohm com porta de 4,5 V: protege contra o polo invertido. Só o C5224305: outros AOD403 '
         'não garantem a porta de 4,5 V', G, 'C5224305')
    resistor('R1', '10k', 'PORTA', 'GND', 'Liga o Q1', G)
    peca('D1', 'Device:D_Zener', 'SMAJ5.0A', SMA, {'1': '5V', '2': 'GND'}, 'SMAJ5.0A', 'Supressor de surto de 5 V', G,
         'C908757')
    peca('C1', 'Device:C_Polarized', '1000uF 10V', 'Capacitor_THT:CP_Radial_D8.0mm_P3.50mm', {'1': '5V', '2': 'GND'},
         'ERR1AM102F12OT', 'Eletrolítico 1000 uF 10 V, 105 graus, 8 x 12 mm', G, 'C106613', 'mao')

    G = 'Controladora com tela'
    peca('D2', 'Device:D_Schottky', 'SS34', SMA, {'1': 'VSYS', '2': '5V'}, 'SS34',
         'Schottky 40 V 3 A: a USB alimenta a controladora, nunca as fitas', G, 'C8678')
    ceramico('C2', '10uF', 'VSYS', 'Alimentação da controladora', G)
    modulo = {'10': 'VSYS', '11': 'GND'}
    modulo.update({PINO_DO_GPIO[gpio]: 'SAIDA%d' % (k + 1) for k, (_, gpio) in enumerate(canais)})
    peca('U1', 'colmeia:ESP32-C6-LCD-1.47', 'ESP32-C6-LCD-1.47', 'colmeia:Waveshare_ESP32-C6-LCD-1.47', modulo,
         'Waveshare ESP32-C6-LCD-1.47-M (com pinos)',
         'Encaixa em 2 soquetes fêmea 1x9, passo 2,54 mm, altura de 8,5 mm (C46595974)', G, montagem='mao')

    G = 'Conversor de 3,3 V para 5 V'
    buffer = {'1': '5V', '19': 'GND', '20': '5V', '10': 'GND'}     # DIR em alto: de A para B; saída sempre ligada
    for k in range(8):
        usado = k < len(canais)
        buffer[str(2 + k)] = 'SAIDA%d' % (k + 1) if usado else 'GND'
        buffer[str(18 - k)] = 'DADOS%d' % (k + 1) if usado else ''
    peca('U2', 'colmeia:74AHCT245_A_para_B', '74AHCT245', 'Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm', buffer, '74AHCT245PW',
         'Oito buffers de entrada TTL (3,3 V é nível alto) e saída de 5 V. AHCT ou HCT, não HC nem AHC', G, 'C554616')
    ceramico('C3', '100nF', '5V', 'Desacoplamento do U2', G)

    for k, (nome, gpio) in enumerate(canais):
        n = k + 1
        G = 'Canal %d: %s (GPIO%d)' % (n, nome.lower(), gpio)
        v, u, base = 'FITA5V_%d' % n, 'U%d' % (10 + n), 10 * n
        ceramico('C%d' % base, '10uF', '5V', 'Entrada da chave', G)
        if len(canais) == 2:
            peca(u, 'colmeia:TPS2595x1', 'TPS259531', 'Package_SON:Texas_DSG0008A_WSON-8-1EP_2x2mm_P0.5mm_EP0.9x1.6mm',
                 {'3': '5V', '4': '5V', '2': '5V', '8': 'GND', '9': 'GND', '5': v, '7': 'LIMITE%d' % n},
                 'TPS259531DSGR', 'Fusível eletrônico. Não trocar pelo TPS259521, que corta a saída em 3,8 V', G,
                 'C2155674')
            resistor('R%d' % base, '499', 'LIMITE%d' % n, 'GND', 'Limite = 2000/R + 0,04 = 4 A. 1%, e nunca menos de 487', G)
        else:
            peca(u, 'colmeia:SY6280', 'SY6280', 'Package_TO_SOT_SMD:SOT-23-5',
                 {'5': '5V', '4': '5V', '2': 'GND', '1': v, '3': 'LIMITE%d' % n}, 'SY6280AAC',
                 'Chave com limite de corrente', G, 'C55136')
            resistor('R%d' % base, '3k6', 'LIMITE%d' % n, 'GND', 'Limite = 6800/R = 1,9 A (1,4 A no pior caso)', G)
        ceramico('C%d' % (base + 1), '10uF', v, 'Saída da chave', G)
        resistor('R%d' % (base + 1), '1k', v, 'LED_%d' % n, 'Corrente do LED', G)
        peca('D%d' % base, 'Device:LED', 'verde', 'LED_SMD:LED_0805_2012Metric', {'1': 'GND', '2': 'LED_%d' % n}, '',
             'Aceso = há 5 V no borne', G, 'C2297')
        resistor('R%d' % (base + 2), '10k', 'SAIDA%d' % n, 'GND', 'Dado em baixo enquanto o ESP32 liga', G)
        resistor('R%d' % (base + 3), '330', 'DADOS%d' % n, 'DADO%d' % n, 'Em série com o dado', G)
        borne('J%d' % (n + 1), nome, 3, {'1': v, '2': 'DADO%d' % n, '3': 'GND'}, G)
    return lista


PLACAS = [dict(pasta='%d-canais' % n, pecas=pecas_de(canais), bandeiras=['5V', 'VSYS', 'GND'], canais=n, modelos=True,
               titulo='colmeia-luz, placa mínima de %d canais' % n, folha='A2' if n < 8 else 'A1',
               largura=360 if n < 8 else 530)
          for n, canais in CANAIS.items()]
