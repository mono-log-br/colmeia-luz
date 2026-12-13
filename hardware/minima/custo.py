"""Custo estimado das placas mínimas, a partir da lista de peças. Uso: python -X utf8 minima/custo.py

Preços em dólar, consultados em 12/12/2026 (JLCPCB e LCSC, sem desconto por quantidade); confira antes de comprar.
"""
import projeto

DOLAR, IMPOSTO = 5.75, 2.0          # 60% de importação e 20% de ICMS por dentro
PRECO = {'C475144': 0.162, 'C475145': 0.2685, 'C5224305': 0.156, 'C908757': 0.032, 'C106613': 0.047, 'C8678': 0.035,
         'C15850': 0.069, 'C554616': 0.175, 'C49678': 0.019, 'C55136': 0.093, 'C2155674': 0.879, 'C2297': 0.016,
         'C7472698': 4.0367, 'C7509568': 3.3963, 'C18359': 0.0054}     # WAGO: preço de 10 ou mais e de 1 ou mais
SOQUETES = 2 * 0.11
CONTROLADORA = 12.31                # Waveshare ESP32-C6-LCD-1.47-M, 4 ou mais, sem o frete dela
PLACA_NUA = {(2, 5): 2, (4, 5): 2, (8, 5): 2, (2, 30): 16, (4, 30): 18.3, (8, 30): 28.7}   # 2 canais e 30: estimado
# Tabela de montagem da JLCPCB: preparação, estêncil, taxa por peça "extended", mão de obra e junta soldada à mão
PREPARO, ESTENCIL, TAXA, MAO_DE_OBRA, JUNTA_MAO, JUNTA = 8.18, 1.53, 3.07, 3.58, 0.0164, 0.0017
BASICAS = {'C17414', 'C17630', 'C17513', 'C15850', 'C49678', 'C8678', 'C2297'}

print('canais  unid.  peças US$  fábrica US$  placa R$  com controladora R$')
for p in projeto.PLACAS:
    pecas = [c for c in p['pecas'] if c['ref'] != 'U1']
    material = SOQUETES + sum(PRECO.get(c['lcsc'], 0.005) for c in pecas)
    tipos = {c['lcsc'] or c['valor'] for c in pecas} - BASICAS
    ligadas = lambda qual: sum(len(c['pinos']) * (2 if c['ref'][0] == 'J' else 1)
                               for c in pecas if (c['montagem'] == 'mao') == qual)
    juntas_mao, juntas = ligadas(True) + 18, ligadas(False)
    for n in (5, 30):
        fabrica = (PLACA_NUA[p['canais'], n] + PREPARO + ESTENCIL + TAXA * (len(tipos) + 1) + MAO_DE_OBRA
                   + n * (JUNTA_MAO * juntas_mao + JUNTA * juntas)) / n
        real = DOLAR * IMPOSTO
        print('%6d %6d %10.2f %12.2f %9.0f %20.0f' % (p['canais'], n, material, fabrica, (material + fabrica) * real,
                                                     (material + fabrica + CONTROLADORA) * real))
