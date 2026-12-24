"""Custo estimado da placa flexível, a partir da lista de peças. Uso: python -X utf8 flexivel/custo.py

Preços em dólar do catálogo da JLCPCB em 22/12/2026, sem desconto por quantidade. As taxas de montagem são as do
orçamento real da placa mínima (../minima/README.md); esta placa ainda não foi orçada no site.
"""
import projeto

DOLAR, IMPOSTO = 5.75, 2.0          # 60% de importação e 20% de ICMS por dentro
PRECO = {'C475144': 0.162, 'C475145': 0.2685, 'C400894': 0.37, 'C19077543': 0.036, 'C19077410': 0.017, 'C127917': 0.19,
         'C2071056': 0.46, 'C167874': 0.05, 'C13585': 0.072, 'C45783': 0.052, 'C15850': 0.069, 'C49678': 0.019,
         'C8678': 0.035, 'C554616': 0.175, 'C34376142': 0.85, 'C2297': 0.016}
SOQUETES = 2 * 0.11
CONTROLADORA = 12.31                # Waveshare ESP32-C6-LCD-1.47-M, 4 ou mais, sem o frete dela
PLACA_NUA = {5: 4, 30: 18.3}
PREPARO, ESTENCIL, TAXA, MAO_DE_OBRA, JUNTA_MAO, JUNTA = 8.24, 1.55, 3.09, 3.61, 0.0164, 0.0017
# pagam a taxa: as peças de máquina fora das listas básica e preferida
COM_TAXA = {'C400894', 'C2071056', 'C167874', 'C34376142', 'C554616'}

pecas = [c for c in projeto.PLACAS[0]['pecas'] if c['ref'] != 'U1']
material = SOQUETES + sum(PRECO.get(c['lcsc'], 0.005) for c in pecas)
ligadas = lambda qual: sum(len(c['pinos']) * (2 if c['ref'][0] == 'J' else 1)
                           for c in pecas if (c['montagem'] == 'mao') == qual)
juntas_mao, juntas = ligadas(True) + 18, ligadas(False)
print('unid.  peças US$  fábrica US$  placa US$  placa R$  com controladora R$')
for n in (5, 30):
    fabrica = (PLACA_NUA[n] + PREPARO + ESTENCIL + TAXA * len(COM_TAXA) + MAO_DE_OBRA
               + n * (JUNTA_MAO * juntas_mao + JUNTA * juntas)) / n
    real = DOLAR * IMPOSTO
    print('%5d %10.2f %12.2f %10.2f %9.0f %20.0f' % (n, material, fabrica, material + fabrica, (material + fabrica) * real,
                                                     (material + fabrica + CONTROLADORA) * real))
