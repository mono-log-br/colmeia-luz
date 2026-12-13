# Placa mínima

Uma placa barata, com caixa impressa em 3D: soquete para a controladora pronta com tela (Waveshare
ESP32-C6-LCD-1.47, a do protótipo), conversor de nível e uma proteção eletrônica de corrente por canal. Foram estudados
2, 4 e 8 canais; **a escolhida é a de 4**.

**Situação em 12/12/2026: a placa de 4 canais está roteada, com ERC e DRC sem violações, e tem arquivos de fabricação para
um lote de 5.** Nada foi comprado, montado nem testado. As de 2 e 8 canais ficaram no estudo, sem trilhas.

| 2 canais, 54 x 60 mm | 4 canais, 88 x 52 mm | 8 canais, 88 x 88 mm |
| --- | --- | --- |
| ![2 canais](imagens/2-canais-cima.png) | ![4 canais](imagens/4-canais-cima.png) | ![8 canais](imagens/8-canais-cima.png) |

Esquemáticos: [2 canais](2-canais/esquematico.pdf), [4 canais](4-canais/esquematico.pdf),
[8 canais](8-canais/esquematico.pdf).

## Comparação

| | 2 canais | 4 canais | 8 canais |
| --- | --- | --- | --- |
| Proteção | TPS259531 | SY6280 | SY6280 |
| Corrente garantida por canal | cerca de 3,7 A | 1,4 A | 1,4 A |
| Limite nominal por canal | 4 A | 1,9 A | 1,9 A |
| Peças por placa | US$ 3,56 | US$ 3,06 | US$ 5,20 |
| Placa montada, 5 unidades | R$ 125 | R$ 115 | R$ 146 |
| Placa montada, 30 unidades | R$ 66 | R$ 63 | R$ 98 |
| Com a controladora, 30 unidades | R$ 208 | R$ 205 | R$ 240 |

**Escolha: 4 canais.** Custa um pouco menos que 2, porque a chave de 4 A é nove vezes mais cara que a de 2 A, e dá dois
pontos de alimentação por lado da estante. Faz sentido ir a 8 só se cada fita tiver de ter a proteção dela.

Os valores têm imposto de importação e não têm frete nem fonte. A conta está em [custo.py](custo.py), com as taxas
acertadas pelo orçamento real da de 4 canais (abaixo): para 5 placas ela dá US$ 9,98 e o orçamento deu US$ 10,11. As de 2
e 8 canais e os lotes de 30 são estimativa.

## Caixa

| Fechada | Aberta |
| --- | --- |
| ![Caixa fechada](imagens/caixa-fechada.png) | ![Caixa aberta](imagens/caixa-aberta.png) |

Duas peças de PETG, sem suporte, cerca de 40 g no total: [base](caixa/base.stl) e [tampa](caixa/tampa.stl). Mede
94 x 58 x 24 mm, 117 mm com as orelhas de fixação. Fecha com 4 parafusos M3 x 12 por baixo, que atravessam a placa e
abrem a rosca na tampa. A tela, os LEDs e as teclas dos bornes ficam à mostra, com os
canais gravados na tampa (F1, F2, T1, T2 e +, D, −); a USB-C e o BOOT (com um clipe) têm furo.
É plástico porque a antena fica dentro. Não é vedada contra água nem poeira.

Material: R$ 8 a R$ 20 por caixa, a R$ 0,20 a R$ 0,50 por grama; serviço de impressão cobra mais, peça cotação.

## Bornes

KF142R, de mola com tecla: aperte a tecla, ponha o fio de até 1,5 mm², solte. São 0,3 mm de vão entre eles na placa.

Os WAGO 2601 de alavanca foram desenhados e deixados de lado pelo preço: num lote de 5, comprados e montados pela JLCPCB,
os 5 bornes custam R$ 225 por placa em vez de R$ 14. Os furos não são os mesmos.

## Fabricação

Em [4-canais/fabricacao](4-canais/fabricacao): `gerbers.zip`, `bom.csv` e `posicoes.csv`, no formato da JLCPCB. O zip muda
de hash a cada geração, mesmo com a placa igual: o do pedido é o que está gravado aqui. Placa de
2 camadas, 88 x 52 mm, 1,6 mm, cobre de 1 oz (35 µm), montagem no lado de cima.

- Giro e posição das peças conferidos na tela de montagem da JLCPCB em 12/12/2026: C1, Q1 e U11 a U14 foram corrigidos, e
  os demais já estavam certos. Depois do pedido, confira também a análise (DFM) que ela publica em 4 a 6 horas.
- S1 e S2 são os soquetes da controladora. Ela é comprada à parte, na versão com pinos (final -M).
- Com os 4 canais no limite (7,6 A), [queda.py](queda.py) calcula no máximo 24 mV de queda na faixa de 5 V e menos de
  0,3 W de perda no cobre da placa.

Orçamento na JLCPCB em 12/12/2026, para 5 placas montadas, com esses três arquivos. Opções: verde, HASL com chumbo,
montagem econômica (Economic), 5 de 5 montadas. As 16 peças tinham estoque.

| Item | US$ |
| --- | --- |
| Placas | 4,00 |
| Peças | 15,80 |
| Taxa das peças fora da lista básica | 12,36 |
| Preparação e estêncil | 9,79 |
| Solda (máquina e manual) | 8,60 |
| **Total, sem frete nem impostos** | **50,55** |

São US$ 10,11 por placa, perto de R$ 116 com dólar a 5,75 e os impostos dobrando o valor. A controladora, a fonte e a caixa são à parte.

Primeira ligação: sem a controladora e sem fitas, com fonte de bancada em 5 V e limite de 0,5 A, meça 5 V em cada borne
e veja os 4 LEDs. Só depois encaixe a controladora, com a USB-C para a borda, e ligue uma fita por vez.

## Como a proteção funciona

A chave segura a corrente no limite. Se o excesso continua, ela esquenta, desliga e religa sozinha quando esfria. Não há
fusível para trocar, e o curto num canal não derruba os outros. O LED do canal apaga quando falta 5 V no borne.

## Ligação

- Cada borne tem +5V, DADO e GND. **Não una o +5V de dois canais na fita**: corte a trilha de +5V entre os trechos e
  mantenha DADO e GND.
- O firmware de hoje só gera dado no GPIO2 e no GPIO3, que são o primeiro canal da frente e o primeiro de trás. Os
  outros canais já servem para alimentar o resto da sequência, com o dado vindo do fim da fita anterior. Dado
  independente neles pede mudança no firmware, no [PROTOCOLO.md](../../PROTOCOLO.md) e na API.
- Com 4 ou 8 canais, baixe o teto de corrente do mapa (`limites.correnteMa`) para uns 5000: o firmware limita o total, não
  cada canal, e muito branco num trecho só pode acionar a proteção.

| Canal | GPIO | 2 canais | 4 canais | 8 canais |
| --- | --- | --- | --- | --- |
| Frente 1 | 2 | sim | sim | sim |
| Trás 1 | 3 | sim | sim | sim |
| Frente 2 | 4 | | sim | sim |
| Trás 2 | 5 | | sim | sim |
| Frente 3 | 0 | | | sim |
| Trás 3 | 1 | | | sim |
| Frente 4 | 18 | | | sim |
| Trás 4 | 19 | | | sim |

Os GPIO4 e 5 também vão ao leitor de cartão da controladora: com 4 ou 8 canais, não use cartão.

## Limites e avisos

- A antena é a da própria controladora: não ponha a placa dentro de caixa de metal.
- Use uma fonte de 5 V fechada e certificada.
- A SY6280 aguenta no máximo 6 V. Uma fonte errada, de 12 V por exemplo, queima a placa; o supressor D1 só segura surtos
  curtos.
- A fonte inteira passa pelo borne de entrada: no máximo 8 A.

## O que falta

Conferir com a peça na mão: o encaixe da controladora nos soquetes, a posição da USB-C e do BOOT nos furos da caixa, o
Wi-Fi com a caixa fechada, os bornes e o aquecimento das chaves com um canal no limite e em curto.

## Como gerar

Na pasta `hardware`, com o KiCad 10 e Python:

- `python -X utf8 gerador/gerar.py minima` refaz os esquemáticos, roda o ERC e confere as ligações. A lista de peças está
  só em [projeto.py](projeto.py).
- Com o Python do KiCad, nesta ordem: `minima/posicionar.py 4` (posições), `minima/rotear.py` (trilhas e DRC),
  `minima/queda.py` (queda de tensão) e `minima/fabricar.py` (arquivos de fabricação).
- Na pasta `caixa`: `npm install`, `node caixa.mjs` (gera os STL e confere que nada encosta na placa) e `sh montar.sh`
  (imagens).

Licença: a mesma da pasta [hardware](../README.md#licença).
