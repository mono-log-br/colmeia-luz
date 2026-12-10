# Hardware da luz da colmeia

Um controlador por módulo de estante (por exemplo 4 linhas x 6 colunas = 24 nichos). Cada módulo tem o controlador,
a fonte e as fitas dele; a colmeia maior é a soma de módulos. Hardware aberto e **sem botão nem sensor de
operação**: o aparelho só mostra.

## A luz na estante

A fita corre inteira pela borda de cada prateleira, do tampo ao piso, **na frente** (leitura) **e atrás**
(embalagem). N linhas de nichos levam N + 1 fitas por lado. O nicho é o vão entre duas fitas, e a luz dele são os
dois trechos que o cercam: o de cima (`c`) e o de baixo (`b`), na largura da coluna. A fita do meio é de dois
nichos (o baixo de uma linha é o cima da seguinte).

As fitas de um lado ficam em série, em **ziguezague**, numa saída só do controlador: o fim de uma liga no começo da
seguinte pela lateral, e o sentido alterna a cada fita. Quem sabe disso é o mapa (calculado pela API a partir das
medidas da estante); o aparelho só acende os índices que o mapa manda.

```
  lado do controlador                                      (frente, como quem lê)
  │
  ▼  DIN
  [■■■]━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━▶ fita 0 ──┐ DOUT
        │   A1   │   A2   │   A3   │   A4   │   A5   │   A6   │                                 │
  ┌──◀━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━[■■■]◀─┘ fita 1 (volta)
  │     │   B1   │   B2   │   B3   │   B4   │   B5   │   B6   │
  └─▶[■■■]━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━▶ fita 2 ──┐
        │   C1   │   C2   │ ...                                                               │
       ...                                                                                   ...

  [■■■] = folga na ponta de cada fita (sem nicho). Os 3 primeiros LEDs da fita 0 são os sinais do aparelho.
  O lado de trás é igual, na outra saída, com as colunas espelhadas (a coluna 1 de quem lê é a da direita de quem
  embala).
```

Deixe uma **folga de 3 LEDs** no começo da fita 0, do lado do controlador: é ali que o aparelho mostra os sinais
dele (azul, âmbar, ciano). As medidas no cadastro da colmeia têm de dizer essa folga para o mapa sair certo.

**30 LEDs por metro bastam** (9 LEDs por trecho num nicho de 30 cm). Com nichos de 30 cm e 6 colunas, cada fita
tem 1,8 m (54 LEDs, mais a folga), e 5 fitas dão uns 270 LEDs por lado.

## Ligação

```
                       FONTE 5 V 10 A (certificada)
                       +5V ─────┬──────────────┬──────────────┬─── ... (uma derivação por fita)
                       GND ──┬──│──────────┬───│──────────┬───│─── ...
                             │  │          │   │          │   │
                             │  │       [FUS 3 A]      [FUS 3 A]
                             │  │          │   │          │   │
                             │  │       ┌──┴───┴──┐    ┌──┴───┴──┐
                             │  │       │ ponta A │    │ ponta A │   (injeção nas DUAS pontas de cada
                             │  │       │ fita 0  │    │ fita 1  │    fita: o fio de +5V/GND da
                             │  │       │ ponta B │    │ ponta B │    derivação vai a uma ponta e à outra)
                             │  │       └─────────┘    └─────────┘
                             │  │        1000 µF entre +5V e GND na entrada de cada fita
                             │  │
     ┌───────────────────────┴──┴──────────────────────┐
     │ PLACA ESP32-C6 (alimentada pelos 5 V da mesma    │
     │ fonte, pela USB-C ou pelo pino 5V; conferir)     │
     │                                                  │
     │ GPIO2 (saída 0) ───────────┐                     │
     │ GPIO3 (saída 1) ─────────┐ │                     │
     │ GND ─────────────────┐   │ │                     │
     └──────────────────────│───│─│─────────────────────┘
                            │   │ │
                 ┌──────────┴───┴─┴───────────────┐
                 │ 74AHCT125 (VCC = 5 V)           │
                 │  1A ◀── GPIO2   1Y ──[330 Ω]────┼──▶ DIN da fita 0 da FRENTE
                 │  2A ◀── GPIO3   2Y ──[330 Ω]────┼──▶ DIN da fita 0 de TRÁS
                 │  1OE, 2OE, 3OE, 4OE ── GND      │
                 │  3A, 4A ── GND (não usadas)     │
                 │  100 nF entre VCC e GND, colado │
                 └─────────────────────────────────┘

  Entre fitas (ziguezague): DOUT de uma ──▶ DIN da seguinte, pela lateral, com o GND junto.
  A alimentação NÃO passa de uma fita para a outra: cada fita tem a derivação dela, com fusível.
```

- **GND comum** entre a fonte, a placa, o 74AHCT125 e todas as fitas. Sem ele, o sinal não chega.
- **74AHCT125**: o ESP32 fala 3,3 V e o LED de 5 V não lê 3,3 V com segurança em fio longo. A família AHCT tem
  entrada TTL (aceita 3,3 V como alto) e saída de 5 V. Os pinos de habilitação (`OE`) são ativos em nível baixo:
  ligue no GND. Entradas sem uso no GND.
- **Resistor de ~330 Ω em série** na saída do conversor, perto dele, antes do fio de dados até a fita.
- **Capacitor de 1000 µF (10 V ou mais)** entre +5V e GND na entrada de cada fita, respeitando a polaridade.
- **Fio de dados** curto, com o GND ao lado (par trançado). Se o controlador ficar longe da primeira fita (mais de
  1 m), leve o conversor para perto dela.
- **Fusível por fita** (3 A) na derivação de +5V de cada fita, e **injeção nas duas pontas** de cada fita.
- **Fonte de 5 V e 10 A**, certificada, com o fusível de entrada dela; tronco de +5V/GND de 1,5 mm² e derivações
  de 0,5 mm².
- Nunca alimente as fitas pela placa (a USB não dá a corrente).

## Dimensionamento da corrente

Um WS2812B tira até ~20 mA por canal (60 mA no branco cheio), mais ~1 mA parado mesmo apagado.

| Situação (módulo 4 x 6, 270 LEDs por lado, os dois lados) | Corrente |
| --- | --- |
| Tudo branco no máximo (540 LEDs x 60 mA) | ~32 A (nunca acontece: o firmware não deixa) |
| Tudo branco com o teto de brilho 160 | ~20 A (também cortado pelo teto de corrente) |
| Teto de corrente do firmware (`CONFIG_COLMEIA_CORRENTE_MAX_MA`, padrão) | 8 A |
| Uso real: uma moldura branca (18 LEDs) + uns 6 trechos de baixo verdes + parado | ~2 a 3 A |

O firmware calcula a corrente do quadro (soma dos canais x mA por canal / 255) e, se passar do teto, escurece tudo
na mesma proporção; o teto vale o menor entre o do mapa (`limites.correnteMa`) e o do Kconfig. A conta não inclui
o ~1 mA parado de cada LED (~0,5 A no módulo inteiro): por isso o teto de 8 A numa fonte de 10 A. Uma fita de
57 LEDs no teto de brilho pede ~2,1 A: daí o fusível de 3 A.

## Peças por módulo (24 nichos, os dois lados)

Sem marcas nem lojas; conferir o certificado (Anatel para o módulo de rádio, Inmetro para a fonte).

| Peça | Quantidade | Observação |
| --- | --- | --- |
| Placa ESP32-C6 com tela (protótipo: ESP32-C6-LCD-1.47) ou módulo ESP32 certificado | 1 | Wi-Fi e TLS no chip |
| Fita de LED endereçável 5 V, 30 LEDs/m (WS2812B ou SK6812 RGB) | ~18 m | 10 fitas de 1,8 m |
| Perfil de alumínio com difusor | ~18 m | um por borda de prateleira |
| Fonte 5 V 10 A certificada | 1 | |
| Conversor de nível 74AHCT125 (DIP-14) | 1 | mais capacitor de 100 nF |
| Resistor 330 Ω 1/4 W | 2 | um por saída |
| Capacitor eletrolítico 1000 µF 10 V+ | 10 | um por fita |
| Porta-fusível + fusível 3 A | 10 | um por fita |
| Fio 1,5 mm² (tronco) e 0,5 mm² (derivações), fio de 3 vias para os dados | conforme a estante | |
| Conectores (borne ou JST de 3 vias), placa padrão, caixa para o controlador | | |

## Montagem

1. Meça a estante: linhas, colunas, largura do nicho, LEDs por metro, de que lado cada fita começa e a folga da
   ponta. Cadastre no web (o mapa sai daí).
2. Cole o perfil na borda da frente e na de trás de cada prateleira, do tampo ao piso (N + 1 por lado).
3. Corte as fitas no comprimento da estante (nos pontos de corte marcados) e ponha nos perfis, alternando o sentido
   (a seta da fita indica o sentido dos dados): fita 0 da esquerda para a direita, fita 1 da direita para a
   esquerda, e assim por diante.
4. Ligue os dados em ziguezague pela lateral (DOUT ▶ DIN, com o GND).
5. Monte o tronco de alimentação com um fusível e um capacitor por fita, e leve +5V/GND às duas pontas de cada fita.
6. Monte o 74AHCT125 e os resistores numa placa padrão junto do controlador, na caixa.
7. Antes de ligar a placa: com a fonte ligada e sem dados, meça 5 V nas duas pontas de cada fita.
8. Grave o firmware, pareie (README da raiz) e use o teste do web (acender nicho a nicho) para conferir o mapa,
   nicho por nicho, nos dois lados.

## Licença

Copyright (c) 2026 mono.log. Este hardware (os documentos desta pasta) é licenciado sob a CERN-OHL-P v2, a licença
de hardware aberto permissiva do CERN: [LICENSE](LICENSE), ou <https://ohwr.org/cern_ohl_p_v2.txt>. É distribuído
SEM QUALQUER GARANTIA, inclusive de COMERCIALIZAÇÃO, QUALIDADE SATISFATÓRIA ou ADEQUAÇÃO A UM FIM ESPECÍFICO (ver a
CERN-OHL-P v2 para as condições aplicáveis). Fonte: <https://github.com/mono-log-br/colmeia-luz>, pasta `hardware/`.
O nome e o símbolo da mono.log não fazem parte da licença (ver a seção Licença do README da raiz).
