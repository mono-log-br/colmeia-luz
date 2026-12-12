"""Placa do controlador da colmeia: lista única de peças e ligações.

Placa de 2 camadas, 115,7 x 98 mm (108 com a língua dos bornes), que desliza nas ranhuras de um perfil de alumínio de 122 x 29 x 100 mm (JLCMC
BR10352: vão de 24,4 mm, ranhura de 2 mm a 3,3 mm do fundo, 116,3 mm de parede a parede). Sobram 19,1 mm acima da
placa e 3,3 mm abaixo. Não há rede elétrica aqui: a fonte fica do lado de fora (Mean Well LPV-60-5, 5 V 8 A, selada).

São quatro saídas de fita, duas por lado da estante, em bornes de mola com tecla de 3 vias por saída (+5 V, dado e GND),
em que o fio entra direto. A placa tem uma língua que sai da caixa por baixo dos bornes, para as teclas ficarem fora.
  - na entrada: proteção contra polo invertido e contra surto;
  - um fusível de carro (mini, 5 A) por saída, acima dela, com a cabeça para fora da tampa: troca-se sem abrir a caixa.
    Os quatro ficam numa segunda placa, em pé atrás da tampa, soldada nesta por uma barra de pinos;
  - depois do fusível, cada saída tem capacitor, conversor do dado e LED próprios: um fusível queimado apaga só aquela
    saída, e nada chega a ela pelas outras.
O ESP32 é alimentado antes dos fusíveis das fitas, ou pela USB: continua no ar com os quatro queimados.

Campos: ref, símbolo, valor, footprint, {pino: rede}, modelo, descrição, grupo, LCSC, montagem ('fabrica', 'mao' ou
'opcional'). Pino sem rede = sem conexão. Código LCSC só onde foi conferido.
"""

PECAS = []


def peca(ref, simbolo, valor, footprint, pinos, modelo='', descricao='', grupo='', lcsc='', montagem='fabrica'):
    PECAS.append(dict(ref=ref, simbolo=simbolo, valor=valor, footprint=footprint, pinos=pinos, modelo=modelo,
                      descricao=descricao, grupo=grupo, lcsc=lcsc, montagem=montagem))


R0805 = 'Resistor_SMD:R_0805_2012Metric'
C0805 = 'Capacitor_SMD:C_0805_2012Metric'
SMA = 'Diode_SMD:D_SMA'
ELETROLITICO = 'Capacitor_THT:CP_Radial_D8.0mm_P3.50mm'


def resistor(ref, valor, a, b, descricao, grupo):
    peca(ref, 'Device:R', valor, R0805, {'1': a, '2': b}, '', descricao, grupo)


def ceramico(ref, valor, rede, descricao, grupo):
    peca(ref, 'Device:C', valor, C0805, {'1': rede, '2': 'GND'}, '', descricao, grupo)

# ---------------------------------------------------------------- Entrada de 5 V
G = 'Entrada de 5 V'
KEFA = 'Borne de mola com tecla, passo 5,08 mm, 15 A, fio de até 1,5 mm2: abre com o dedo'
peca('J1', 'Connector_Generic:Conn_01x02', '5V', 'colmeia:KF142R-5.08-2P', {'1': 'ENTRADA_5V', '2': 'GND'},
     'Kefa KF142R-5.08-2P', KEFA, G, 'C475144', 'mao')
# Polo invertido: o P-MOSFET conduz da entrada (dreno) para a placa (fonte) só com o polo certo. Um diodo no lugar
# perderia meio volt, que faz falta na ponta da fita. Dois em paralelo dividem os 8 A e esquentam menos.
for ref in ('Q1', 'Q2'):
    peca(ref, 'Transistor_FET:Q_PMOS_GDS', 'DMP3010LK3', 'Package_TO_SOT_SMD:TO-252-2',
         {'1': 'PORTA', '2': 'ENTRADA_5V', '3': '5V'}, 'DMP3010LK3-13',
         'P-MOSFET 30 V, TO-252, para porta de 4,5 V: protege contra o polo invertido', G, 'C154730')
resistor('R1', '10k', 'PORTA', 'GND', 'Liga o Q1 e o Q2', G)
peca('D1', 'Device:D_Zener', 'SMAJ5.0A', SMA, {'1': '5V', '2': 'GND'}, 'SMAJ5.0A', 'Supressor de surto de 5 V, 400 W',
     G, 'C908757')

# ---------------------------------------------------------------- Botões
G = 'Botões'
# Dois botões no painel, em GPIOs comuns: apertar um deles ao ligar não muda nada. O GPIO9, que ao ligar põe o chip no
# modo de gravação, fica num botão dentro da caixa, só para recuperar um aparelho que não aceita mais a USB.
for ref, r, nome, rede, faz in (('SW1', 'R16', 'MODO', 'BOTAO_MODO', 'troca o modo das fitas (normal, demo, teste)'),
                                ('SW2', 'R17', 'CONFIG', 'BOTAO_CONFIG', 'abre a configuração do Wi-Fi')):
    peca(ref, 'Switch:SW_Push', nome, 'Button_Switch_THT:SW_Tactile_SPST_Angled_PTS645Vx39-2LFS',
         {'1': rede, '2': 'GND'}, 'C&K PTS645VL39-2LFS', 'Botão deitado, sai pelo painel: ' + faz, G, montagem='mao')
    resistor(r, '10k', '+3V3', rede, 'Botão %s solto = nível alto' % nome, G)
for ref, nome, rede, faz in (('SW3', 'RESET', 'EN', 'reinício'), ('SW4', 'GRAVAR', 'GRAVAR', 'modo de gravação')):
    peca(ref, 'Switch:SW_Push', nome, 'Button_Switch_SMD:SW_Push_1P1T_XKB_TS-1187A', {'1': rede, '2': 'GND'},
         'TS-1187A-B-A-B', 'Botão interno: ' + faz, G, 'C318884')

# ---------------------------------------------------------------- Fusíveis, um por saída, na placa em pé
# As saídas 0 e 1 são as de hoje no firmware (GPIO2 e GPIO3). A 2 e a 3 (GPIO4 e GPIO5) ficam prontas na placa, mas o
# firmware e o protocolo ainda só conhecem duas.
# (nome na placa, saída, fusível, capacitor, resistor do LED, LED, conversor, desacoplamento, resistor da entrada,
# resistor do dado), na ordem da tampa
SAIDAS = [('FRENTE 1', 0, 'F1', 'C1', 'R2', 'D2', 'U3', 'C3', 'R5', 'R7'),
          ('FRENTE 2', 2, 'F2', 'C2', 'R3', 'D3', 'U7', 'C11', 'R18', 'R20'),
          ('TRÁS 1', 1, 'F3', 'C13', 'R4', 'D4', 'U4', 'C4', 'R6', 'R8'),
          ('TRÁS 2', 3, 'F4', 'C14', 'R22', 'D6', 'U8', 'C12', 'R19', 'R21')]
G = 'Fusíveis (placa em pé)'
# Cada pino de 2,54 mm leva até 3 A: quatro trazem os 5 V e dois levam cada saída.
BARRA = ['5V'] * 4 + ['FITA5V_%d' % s[1] for s in SAIDAS for _ in range(2)]
BARRA = {str(k + 1): rede for k, rede in enumerate(BARRA)}
peca('J6', 'Connector_Generic:Conn_01x12', 'FUSÍVEIS', 'Connector_PinHeader_2.54mm:PinHeader_1x12_P2.54mm_Horizontal',
     BARRA, 'Barra de 12 pinos em L, 2,54 mm', 'Lado da placa principal', G, montagem='mao')
peca('J7', 'Connector_Generic:Conn_01x12', 'PRINCIPAL', 'Connector_PinHeader_2.54mm:PinHeader_1x12_P2.54mm_Vertical',
     BARRA, 'Furos para a barra do J6', 'Lado da placa dos fusíveis: só os furos, a barra é a do J6', G, montagem='mao')
for nome, s, f, *_ in SAIDAS:
    peca(f, 'Device:Fuse', '5A', 'colmeia:PortaFusivelMini_Littelfuse_01530008', {'1': '5V', '2': 'FITA5V_%d' % s},
         'Littelfuse 01530008Z', 'Porta-fusível para fusível de carro mini (ATM), 32 V; fusível de 5 A: ' + nome, G,
         'C206907', 'mao')

# ---------------------------------------------------------------- As quatro saídas
for nome, s, _, c_grande, r_led, led, u, c, r_entrada, r_dado in SAIDAS:
    G = 'Saída: ' + nome.lower()
    v = 'FITA5V_%d' % s
    peca(c_grande, 'Device:C_Polarized', '1000uF 10V', ELETROLITICO, {'1': v, '2': 'GND'}, 'ERR1AM102F12OT',
         'Eletrolítico 1000 uF 10 V, 105 graus, 8 x 12 mm', G, 'C106613')
    resistor(r_led, '1k', v, 'LED_%d' % s, 'Corrente do LED', G)
    peca(led, 'Device:LED', 'verde 3mm', 'LED_THT:LED_D3.0mm_Horizontal_O1.27mm_Z2.0mm',
         {'1': 'GND', '2': 'LED_%d' % s}, '', 'LED verde de 3 mm deitado, no painel da tela: aceso = fusível inteiro', G,
         montagem='mao')
    # 74AHCT1G125: entrada TTL (3,3 V é nível alto) e saída de 5 V. Alimentado depois do fusível da própria saída: sem
    # 5 V nela ele também está desligado e não empurra corrente pelo dado.
    peca(u, '74xGxx:74AHCT1G125', 'SN74AHCT1G125DBVR', 'Package_TO_SOT_SMD:SOT-23-5',
         {'1': 'GND', '2': 'SAIDA%d' % s, '3': 'GND', '4': 'DADOS%d' % s, '5': v}, 'SN74AHCT1G125DBVR',
         'Conversor de nível 3,3 V para 5 V. AHCT, não HC nem AHC', G, 'C7484')
    ceramico(c, '100nF', v, 'Desacoplamento do ' + u, G)
    resistor(r_entrada, '10k', 'SAIDA%d' % s, 'GND', 'Segura a entrada em baixo enquanto o ESP32 liga', G)
    resistor(r_dado, '330', 'DADOS%d' % s, 'DADO%d' % s, 'Em série com o dado', G)
for ref, nome, a, b in (('J2', 'FRENTE 1 E 2', 0, 2), ('J3', 'TRÁS 1 E 2', 1, 3)):
    peca(ref, 'Connector_Generic:Conn_01x06', nome, 'colmeia:KF142R-5.08-6P',
         {'1': 'FITA5V_%d' % a, '2': 'DADO%d' % a, '3': 'GND', '4': 'FITA5V_%d' % b, '5': 'DADO%d' % b, '6': 'GND'},
         'Kefa KF142R-5.08-6P', KEFA, 'Bornes das fitas', 'C475148', 'mao')

# ---------------------------------------------------------------- USB e 3,3 V
G = 'USB-C e regulador de 3,3 V'
peca('J4', 'Connector:USB_C_Receptacle_USB2.0_16P', 'USB-C', 'Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12',
     {'A1': 'GND', 'A12': 'GND', 'B1': 'GND', 'B12': 'GND', 'A4': 'USB_5V', 'A9': 'USB_5V', 'B4': 'USB_5V',
      'B9': 'USB_5V', 'A5': 'USB_CC1', 'B5': 'USB_CC2', 'A6': 'USB_DP', 'B6': 'USB_DP', 'A7': 'USB_DN', 'B7': 'USB_DN',
      'SH': 'GND'}, 'HRO TYPE-C-31-M-12', 'USB-C: gravação e registro', G, 'C165948')
resistor('R9', '5k1', 'USB_CC1', 'GND', 'Pede 5 V ao carregador USB-C', G)
resistor('R10', '5k1', 'USB_CC2', 'GND', 'Pede 5 V ao carregador USB-C', G)
peca('U5', 'Power_Protection:USBLC6-2SC6', 'USBLC6-2SC6', 'Package_TO_SOT_SMD:SOT-23-6',
     {'1': 'USB_DP', '6': 'USB_DP', '3': 'USB_DN', '4': 'USB_DN', '2': 'GND', '5': 'USB_5V'}, 'USBLC6-2SC6',
     'Proteção da USB contra descarga estática', G, 'C2827654')
# Dois diodos juntam a fonte e a USB: a USB alimenta só o ESP32, nunca as fitas nem a saída da fonte. O ESP32 fica antes
# dos fusíveis das fitas; o rearmável protege as trilhas dele, porque a fonte sozinha entrega até 12 A num curto.
peca('F5', 'Device:Polyfuse', '1,1A', 'Fuse:Fuse_1812_4532Metric', {'1': '5V', '2': 'ESP_5V'}, '',
     'Fusível rearmável 1812, 1,1 A de trabalho, 6 V ou mais', G)
for ref, origem in (('D5', 'ESP_5V'), ('D7', 'USB_5V')):
    peca(ref, 'Device:D_Schottky', 'SS34', SMA, {'1': 'VSYS', '2': origem}, 'SS34', 'Schottky 40 V 3 A', G, 'C8678')
ceramico('C5', '10uF', 'VSYS', 'Entrada do regulador', G)
peca('U2', 'Regulator_Linear:TLV1117-33', 'TLV1117LV33', 'Package_TO_SOT_SMD:SOT-223-3_TabPin2',
     {'1': 'GND', '2': '+3V3', '3': 'VSYS'}, 'TLV1117LV33DCYR',
     'Regulador de 3,3 V 1 A, queda de até 0,46 V (a versão LV: a comum precisa de mais que os 4,5 V daqui)', G,
     'C15578')
ceramico('C6', '22uF', '+3V3', 'Saída do regulador', G)

# ---------------------------------------------------------------- Controlador
G = 'ESP32-C6'
# A antena sai por um cabo W.FL (MHF III, menor que o U.FL) até o SMA do painel; o ganho certificado vai até 2,33 dBi.
PINOS_U1 = {str(n): 'GND' for n in [1, 2, 11, 14] + list(range(36, 54))}
PINOS_U1.update({'3': '+3V3', '5': 'SAIDA0', '6': 'SAIDA1', '9': 'SAIDA2', '10': 'SAIDA3', '8': 'EN',
                 '15': 'SPI_MOSI', '16': 'SPI_SCLK', '17': 'USB_DN', '18': 'USB_DP', '19': 'TELA_CS', '20': 'TELA_DC', '22': 'IO8', '23': 'GRAVAR',
                 '12': 'BOTAO_MODO', '13': 'BOTAO_CONFIG',
                 '24': 'REDE_RST', '25': 'SPI_MISO', '26': 'REDE_CS', '27': 'TELA_RST', '28': 'TELA_BL',
                 '29': 'REDE_INT'})
peca('U1', 'RF_Module:ESP32-C6-MINI-1', 'ESP32-C6-MINI-1U-H4', 'colmeia:ESP32-C6-MINI-1U', PINOS_U1,
     'ESP32-C6-MINI-1U-H4', 'ESP32-C6 com 4 MB e conector W.FL para antena externa, até 105 graus', G, 'C20627095')
ceramico('C7', '10uF', '+3V3', 'Alimentação do ESP32', G)
ceramico('C8', '100nF', '+3V3', 'Alimentação do ESP32', G)
resistor('R11', '10k', '+3V3', 'EN', 'Com o C9, atrasa a partida até o 3,3 V firmar', G)
ceramico('C9', '1uF', 'EN', 'Atraso da partida', G)
resistor('R12', '10k', '+3V3', 'GRAVAR', 'GPIO9 em alto: partida normal', G)
resistor('R13', '10k', '+3V3', 'IO8', 'GPIO8 em alto: exigido para gravar pela USB', G)

# ---------------------------------------------------------------- Tela e rede cabeada
G = 'Tela'
# Ordem dos pinos impressa no módulo: VCC, GND, DIN, CLK, CS, DC, RST, BL. O cabo tem de ser pino a pino.
peca('J5', 'Connector_Generic:Conn_01x08', 'TELA', 'Connector_JST:JST_PH_B8B-PH-K_1x08_P2.00mm_Vertical',
     {'1': '+3V3', '2': 'GND', '3': 'SPI_MOSI', '4': 'SPI_SCLK', '5': 'TELA_CS', '6': 'TELA_DC', '7': 'TELA_RST',
      '8': 'TELA_BL'}, 'JST B8B-PH-K', 'Cabo da tela Waveshare 1.47inch LCD Module (ST7789V3), PH 2,0 mm', G,
     montagem='mao')
resistor('R14', '10k', '+3V3', 'TELA_CS', 'Tela fora do barramento enquanto o ESP32 liga', G)
G = 'Rede cabeada (opcional)'
peca('U6', 'colmeia:WIZ850io', 'WIZ850io', 'colmeia:WIZ850io',
     {'1': 'GND', '2': 'GND', '3': 'SPI_MOSI', '4': 'SPI_SCLK', '5': 'REDE_CS', '6': 'REDE_INT', '7': 'GND',
      '8': '+3V3', '9': '+3V3', '11': 'REDE_RST', '12': 'SPI_MISO'}, 'WIZnet WIZ850io',
     'Módulo W5500 com RJ45 e transformador; só o lugar fica previsto', G, 'C134462', 'opcional')
resistor('R15', '10k', '+3V3', 'REDE_CS', 'Módulo fora do barramento enquanto o ESP32 liga', G)
ceramico('C10', '10uF', '+3V3', 'Alimentação do módulo', G)

# Bandeiras de alimentação (só no esquemático, para o ERC): redes que chegam por peça passiva.
BANDEIRAS = ['FITA5V_0', 'FITA5V_1', 'FITA5V_2', 'FITA5V_3', 'VSYS', 'GND']

PLACAS = [dict(pasta='', pecas=PECAS, bandeiras=BANDEIRAS, titulo='colmeia-luz, controladora completa', folha='A1',
               largura=530)]
