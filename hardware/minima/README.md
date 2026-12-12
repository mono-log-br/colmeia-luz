# Placa mínima

Uma placa barata, com caixa impressa em 3D: soquete para a controladora pronta com tela (Waveshare ESP32-C6-LCD-1.47, a do protótipo),
conversor de nível e uma proteção eletrônica de corrente por canal. Foram estudados 2, 4 e 8 canais; **a escolhida é a de 4**.

**Situação em 12/12/2026: os três esquemáticos estão prontos e conferidos; as peças estão numa posição proposta, sem
trilhas.** Não há arquivo de fabricação. Nada foi comprado nem montado.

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
| Placa montada, 5 unidades | R$ 148 | R$ 145 | R$ 176 |
| Placa montada, 30 unidades | R$ 71 | R$ 69 | R$ 104 |
| Com a controladora, 30 unidades | R$ 213 | R$ 211 | R$ 245 |

**Escolha: 4 canais.** Custa o mesmo que 2, porque a chave de 4 A é nove vezes mais cara que a de 2 A, e dá dois
pontos de alimentação por lado da estante. Faz sentido ir a 8 só se cada fita tiver de ter a proteção dela.

Os valores têm imposto de importação e não têm frete nem fonte. A conta está em [custo.py](custo.py); margem de 20%.

## Caixa

| Fechada | Aberta |
| --- | --- |
| ![Caixa fechada](imagens/caixa-fechada.png) | ![Caixa aberta](imagens/caixa-aberta.png) |

Duas peças de PETG, sem suporte, cerca de 40 g no total: [base](caixa/base.stl) e [tampa](caixa/tampa.stl). Mede
94 x 58 x 24 mm, 117 mm com as orelhas de fixação. Fecha com 4 parafusos M3 x 12 por baixo, que atravessam a placa e
abrem a rosca na tampa. A tela, os LEDs e as teclas dos bornes ficam à mostra; a USB-C e o BOOT (com um clipe) têm furo.
É plástico porque a antena fica dentro. Não é vedada contra água nem poeira.

Material: R$ 8 a R$ 20 por caixa, a R$ 0,20 a R$ 0,50 por grama; serviço de impressão cobra mais, peça cotação.

## Bornes WAGO

A placa usa bornes KF142R (mola com tecla), compatíveis no uso. Troca dos 5 bornes por WAGO originais, acréscimo por
placa, com imposto e sem frete; o preço do borne de 2 vias em quantidade é estimado:

| Borne | 5 placas | 30 placas |
| --- | --- | --- |
| KF142R, o do projeto | R$ 14 no total, já na conta | R$ 14 no total, já na conta |
| WAGO 236 (mola) | + R$ 134 | + R$ 91 |
| WAGO 2601 (alavanca, passo de 3,5 mm, fio até 1,5 mm²) | + R$ 135 | + R$ 90 |
| WAGO 2604 (alavanca, passo de 5 mm) | + R$ 210 | + R$ 155 |

Qualquer WAGO muda o desenho dos furos e a frente da caixa.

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

1. Rotear a placa de 4 canais, passar o DRC e gerar os arquivos de fabricação.
2. Conferir com a peça na mão: o encaixe da controladora nos soquetes, a posição da USB-C e do BOOT nos furos
   da caixa, o Wi-Fi com a caixa fechada, os bornes e o aquecimento das chaves com um canal
   no limite e em curto.

## Como gerar

Na pasta `hardware`, com o KiCad 10 e Python:

- `python -X utf8 gerador/gerar.py minima` refaz os esquemáticos, roda o ERC e confere as ligações. A lista de peças está
  só em [projeto.py](projeto.py).
- `python -X utf8 minima/posicionar.py`, com o Python do KiCad, refaz as posições e as imagens.

- Na pasta `caixa`: `npm install`, `node caixa.mjs` (gera os STL e confere que nada encosta na placa) e `sh montar.sh`
  (imagens).

Licença: a mesma da pasta [hardware](../README.md#licença).
