# Controladora completa

O desenho com tudo o que foi pedido: caixa de alumínio, tela, antena externa, quatro saídas de fita com fusível
trocado por fora e lugar para rede cabeada.

**Situação em 12/12/2026: esquemático pronto e conferido; placa ainda não posicionada nem roteada.** Não há arquivo de
fabricação. Nada foi comprado nem montado.

| Lado da tela | Lado dos conectores |
| --- | --- |
| ![Lado da tela](imagens/tras.png) | ![Lado dos conectores](imagens/painel.png) |

Outras vistas: [fusíveis](imagens/fusiveis.png), [com a fonte](imagens/conjunto.png),
[caixa aberta](imagens/aberta.png), [só a placa](imagens/placa.png). Esquemático: [esquematico.pdf](esquematico.pdf).

## O que tem

- **Caixa**: perfil de alumínio JLCMC BR10352, 122 x 29 x 100 mm. As duas tampas são placas de circuito pretas.
- **Fonte fora da caixa**: Mean Well LPV-60-5 (5 V, 8 A, selada). Dentro da caixa só há 5 V.
- **Quatro saídas**: Frente 1, Frente 2, Trás 1 e Trás 2. Cada uma com borne de mola com tecla (+5V, DADO e GND, o fio
  entra direto), fusível de carro mini de 5 A trocado por fora, capacitor, conversor de nível e uma luz que apaga
  quando o fusível queima.
- **Os fusíveis** ficam numa segunda placa, em pé atrás da tampa e alinhada com as saídas.
- **ESP32-C6 com antena externa**, alimentado antes dos fusíveis das fitas: fica no ar mesmo com os quatro queimados.
- **Tela** de 1,47 polegada, **USB-C** e os botões **MODO** e **CONFIG** no painel. GRAVAR e RESET ficam dentro.
- **Rede cabeada**: só o lugar do módulo WIZ850io e a janela do RJ45.
- **Proteção** contra polo invertido e contra surto na entrada de 5 V.

## Custo estimado por controladora

Levantado em 12/12/2026, dólar a R$ 5,75. Importação calculada com 60% de imposto e 20% de ICMS por dentro. Margem de
20% para mais ou para menos.

| Item | 5 unidades | 30 unidades |
| --- | --- | --- |
| Placa fabricada e montada, com as peças | R$ 323 | R$ 214 |
| Caixa e duas tampas | R$ 51 | R$ 36 |
| Tela | R$ 115 | R$ 115 |
| Frete (estimativa) | R$ 92 | R$ 58 |
| Fonte, comprada no Brasil | R$ 180 | R$ 180 |
| Antena e cabo (estimativa) | R$ 60 | R$ 60 |
| Fusíveis e miudezas (estimativa) | R$ 16 | R$ 16 |
| **Total** | **R$ 837** | **R$ 679** |

Fora da conta: fitas de LED, instalação, rede cabeada (cerca de R$ 270 a mais) e o amarelo impresso na tampa.

## Como gerar

- `python -X utf8 gerador/gerar.py completa`, na pasta `hardware` (KiCad 10 e Python), refaz a biblioteca, o esquemático e o PDF, roda o ERC e confere cada
  ligação. A lista de peças e ligações está só em [projeto.py](projeto.py); não edite o `.kicad_sch` à
  mão. A variável `KICAD` diz onde está o programa.
- `cd modelo3d && npm install && sh montar.sh` (Node e Chrome) refaz o modelo 3D (`caixa-e-placa.html`, gira no
  navegador) e as imagens.

## O que falta

1. Posicionar e rotear as duas placas, passar o DRC e gerar as tampas e os arquivos de fabricação.
2. Trocar duas peças: o botão PTS645VL39-2LFS está sem estoque na LCSC, e falta escolher o fusível rearmável F5 (1812,
   1,1 A).
3. Conferir com a peça na mão: as ranhuras da caixa, a folga entre os fusíveis e as teclas (quase zero no modelo), o
   encaixe do porta-fusível genérico, o apoio da placa dos fusíveis e o cabo da antena (W.FL, menor que o U.FL).
4. Ensaiar o curto: a fonte pode se proteger e cortar antes de o fusível queimar.
5. Firmware: hoje ele conhece duas saídas (GPIO2 e GPIO3). As saídas Frente 2 (GPIO4) e Trás 2 (GPIO5) pedem mudança
   no firmware, no [PROTOCOLO.md](../../PROTOCOLO.md) e na API. Também mudam os botões (MODO no GPIO0, CONFIG no
   GPIO1).

Licença: a mesma da pasta [hardware](../README.md#licença). O nome e o símbolo da mono.log não fazem parte dela.
