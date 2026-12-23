# Placa flexível: 5 a 24 V

A [placa mínima](../minima/README.md) de 4 canais com entrada de 5 V a 24 V, para fitas endereçáveis de 5, 12 ou 24 V.
Mesmo tamanho (88 x 52 mm), mesmos furos, bornes e controladora: serve a [mesma caixa](../minima/README.md#caixa).

**Situação em 22/12/2026: roteada, com ERC e DRC sem violações e arquivos de fabricação gerados. Não foi orçada no site
da JLCPCB, nem comprada, montada ou testada.** A placa mínima de 5 V continua sendo a que foi orçada.

| Por cima | Em perspectiva |
| --- | --- |
| ![Por cima](imagens/placa-cima.png) | ![Em perspectiva](imagens/placa-perspectiva.png) |

Esquemático: [placa/esquematico.pdf](placa/esquematico.pdf).

**A fita recebe a tensão da fonte.** A fonte tem de ser da tensão da fita: fita de 5 V numa placa alimentada com 12 ou
24 V queima a fita.

## O que muda em relação à placa mínima

| Parte | Mínima (5 V) | Flexível (5 a 24 V) |
| --- | --- | --- |
| Proteção por canal | SY6280, até 6 V, 1,9 A | MX26631S, até 40 V, 2 A |
| Alimentação da controladora | direto da entrada | conversor AP63205 para 5 V, com indutor |
| Polo invertido | AOD403, 30 V | AOD4185, 40 V, com zener de 12 V na porta |
| Supressor de surto | SMAJ5.0A | SMAJ26A |
| Capacitor de entrada | 1000 uF 10 V, 8 mm | 470 uF 35 V, 10 mm |
| Capacitores dos canais | 10 uF 25 V | 10 uF 50 V |
| LED do canal | resistor de 1 k | resistor de 4,7 k |
| Peças por placa | US$ 3,06 | US$ 7,20 |
| Placa montada, 5 unidades | R$ 115 | R$ 170 |
| Placa montada, 30 unidades | R$ 63 | R$ 113 |

O custo desta placa é estimativa de [custo.py](custo.py), com as taxas do orçamento real da placa mínima; tem imposto de
importação e não tem frete, fonte, controladora nem caixa.

## Limites

- Entrada: de 5 a 24 V nominais, **no máximo 26 V**. O supressor D1 começa a conduzir perto de 29 V.
- Cada canal: 2 A (o limite fica entre 1,6 e 2,4 A). São 10 W em 5 V, 24 W em 12 V e 48 W em 24 V.
- A fonte inteira passa pelo borne de entrada: no máximo 8 A.
- Em 5 V a chave precisa de pelo menos 4,5 V na placa: com cabo fino e comprido da fonte, o canal pode desligar.
- Em 5 V o conversor só deixa a tensão passar: a controladora recebe uns 4,5 V, o que basta para ela.
- A antena é a da controladora: não ponha a placa dentro de caixa de metal.

## Como a proteção funciona

A chave segura a corrente em 2 A. Se o excesso continua, ela esquenta, desliga e tenta de novo depois de 1 segundo. Não há
fusível para trocar, e o curto num canal não derruba os outros. O LED do canal acende quando há tensão no borne; em 5 V
ele fica fraco.

## Ligação

Igual à da [placa mínima](../minima/README.md#ligação): cada borne tem V+, DADO e GND, os mesmos GPIOs, e o firmware de
hoje só gera dado nos canais Frente 1 e Trás 1. O dado sai em 5 V, que serve para fitas de 5, 12 e 24 V.

No firmware, o teto de corrente do mapa (`limites.correnteMa`) faz a conta por LED de 5 V. Em fita de 12 ou 24 V o consumo
por ponto é outro: revise esse valor antes de usar. Não foi mexido no firmware.

## Fabricação

Em [placa/fabricacao](placa/fabricacao): `gerbers.zip`, `bom.csv` e `posicoes.csv`, no formato da JLCPCB. Placa de
2 camadas, 1,6 mm, cobre de 1 oz, montagem no lado de cima. Com os 4 canais em 2 A, [queda.py](queda.py) calcula no
máximo 24 mV de queda na faixa de entrada e menos de 0,3 W de perda no cobre.

Antes de pedir:

- **Confira na tela de montagem o giro do U3 e das chaves U11 a U14.** Eles usam a mesma regra que deu certo na placa
  mínima, mas esses dois encapsulamentos não foram vistos lá.
- **Confira a folha de dados do MX26631S** (C34376142). A pinagem e a fórmula do limite foram tiradas do texto dela; a
  figura do circuito de exemplo não foi lida. Três ligações dependem disso: UVLO na entrada (no GND ele só liga acima
  de 15 V), SHDN solto (não aguenta mais de 5,5 V) e 20 k no ILIM.
- O MX26631S tinha cerca de 3.100 unidades em estoque em 22/12/2026. O RS2604YTDB8 (C48945868) é alternativa mais
  barata, mas tem outro encapsulamento e pede outra placa.

Primeira ligação: sem a controladora e sem fitas, com fonte de bancada em 5 V e limite de 0,5 A, meça a tensão em cada
borne e 5 V no pino de alimentação do soquete. Repita em 12 e em 24 V. Só depois encaixe a controladora.

## O que falta

- Testar com a peça na mão: partida em 5 V, 12 V e 24 V; curto e sobrecarga em cada canal; aquecimento das chaves e do Q1
  (em 5 V e 8 A ele dissipa até 1,3 W); ligar uma fita comprida em 24 V, que pode fazer a chave desligar e tentar de novo
  ao carregar os capacitores dela.
- Testar o Wi-Fi: o conversor fica debaixo da controladora.
- Surto: o D1 pode deixar passar até 42 V por instantes, e o U3 aguenta 35 V. Com fonte fechada e certificada isso não
  deve acontecer; não foi ensaiado.
- Orçar no site da JLCPCB, como foi feito com a placa mínima.

## Como gerar

Na pasta `hardware`, com o KiCad 10 e Python:

- `python -X utf8 gerador/gerar.py flexivel` refaz o esquemático, roda o ERC e confere as ligações. A lista de peças está
  só em [projeto.py](projeto.py).
- Com o Python do KiCad, nesta ordem: `flexivel/posicionar.py`, `flexivel/rotear.py` (uns 5 minutos),
  `flexivel/queda.py` e `flexivel/fabricar.py`.

Os scripts de posição, trilhas, queda e fabricação são cópias adaptadas dos da placa mínima.

Licença: a mesma da pasta [hardware](../README.md#licença).
