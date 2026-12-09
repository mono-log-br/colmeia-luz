# Protocolo do aparelho com a API

O aparelho só lê. Ele troca o código de pareamento por um token, uma vez, e daí em diante abre um fluxo de eventos
(SSE) e desenha o que chega. Não conhece pedido, produto nem onda: recebe o **mapa** (que LEDs são de qual nicho) e o
**quadro** (que trechos acendem, com que cor e ritmo). Este arquivo é o contrato entre o firmware, o simulador e a API
do saas (`api/ColmeiaLuz/` lá).

Endereço base: `https://app.mono.log.br` (produção). A página de configuração do aparelho aceita outro (o stage, uma
máquina de desenvolvimento).

## Pareamento

Alguém gera o código de 15 minutos no web (tela Luzes da colmeia, no módulo de luz). O instalador o digita na página
de configuração do aparelho, com o Wi-Fi do galpão. O aparelho chama, sem token:

```
POST /api/AparelhoLuz/pareamento
Content-Type: application/json

{ "dsCodigo": "ABCD-2345", "dsVersao": "0.1.0", "nrVersao": 100, "dsMac": "40:4C:CA:00:00:01", "dsPlaca": "ESP32-C6-LCD-1.47" }
```

- `200`: `{ "token": "...", "dsCliente": "...", "dsGalpao": "...", "dsModulo": "C1 / módulo 1" }`. O aparelho grava o
  token na NVS e passa a abrir o fluxo.
- `400` (ProblemDetails, `detail` com o motivo): código errado ou vencido. A página mostra o `detail`.
- `429`: tentativas demais do mesmo IP. A página pede para esperar.

O código é aceito com ou sem hífen, em minúsculas ou maiúsculas.

## Fluxo de eventos

```
GET /api/AparelhoLuz/eventos
Accept: text/event-stream
X-Aparelho-Token: <token>
X-Aparelho-Versao: 0.1.0
```

- `401`: token desconhecido ou aparelho desconectado no web. O aparelho apaga o token e volta ao modo de configuração.
- `404`: fluxo desligado na API. O aparelho espera 60 s e tenta de novo.
- Outro erro ou queda: tenta de novo em 1, 2, 4, 8, 16 e 30 s (no máximo 30 s), com um sorteio de até 20% a mais.
  Com o `retry:` do fluxo, ele é a primeira espera no lugar de 1 s. A contagem volta ao começo a cada evento recebido.

O fluxo termina sozinho de tempos em tempos (duração máxima da API, uma atualização dela); o aparelho reconecta e
recebe tudo de novo. Os eventos:

### `mapa`: o primeiro de cada conexão, e de novo quando o cadastro muda

```json
{
  "dsModulo": "C1 / módulo 1",
  "saidas": [ { "lado": "F", "leds": 270 }, { "lado": "T", "leds": 270 } ],
  "nichos": [
    { "c": "A1", "F": { "c": [1, 7], "b": [98, 104] }, "T": { "c": [1, 7], "b": [98, 104] } }
  ],
  "limites": { "brilho": 160, "correnteMa": 8000, "maPorCanal": 20 },
  "versao": { "atual": 100, "minima": 100, "url": "/colmeia-luz.bin", "sha256": "..." }
}
```

- `saidas`: uma por lado (`F` frente, a da leitura; `T` trás, a da embalagem), na ordem das saídas do controlador
  (saída 0, saída 1). A colmeia encostada na parede só tem a `F`. `leds` é o total da corrente de fitas daquela saída.
- `nichos[].c`: o código do nicho (linha em letra, de cima para baixo; coluna em número, da esquerda de quem lê).
- `nichos[].F` e `.T`: os trechos do nicho em cada lado, `c` o de cima e `b` o de baixo, como `[primeiro, último]`,
  índices de LED na corrente da saída (começa em 0, os dois inclusive). O cálculo (ziguezague, espelho de trás) é da
  API; o aparelho só acende os índices.
- `limites.brilho`: teto de cada canal (0 a 255) depois da cor. `correnteMa`: teto da soma de todas as saídas.
  `maPorCanal`: corrente de um canal no máximo (WS2812B: 20 mA). O aparelho calcula a corrente do quadro e, se passar
  do teto, escurece tudo na mesma proporção. O firmware tem os próprios tetos (Kconfig) e usa o menor dos dois.
- `versao`: a versão publicada e a mínima (código inteiro, `0.1.0` = 100). Abaixo da mínima, o aparelho se atualiza
  antes de acender qualquer nicho. Acima da mínima e abaixo da atual, se atualiza quando o quadro estiver sem nada
  aceso. `url` é relativa ao endereço base; `sha256` do `.bin`. Sem versão publicada, `versao` vem `null`.

Até receber o primeiro `mapa` da conexão, o aparelho não acende nicho nenhum.

### `quadro`: o estado inteiro do que acende

```json
{ "seq": 41, "acesos": [ { "n": "A2", "l": "F", "t": "M", "c": "FFFFFF", "r": "F" } ] }
```

- **Inteiro, nunca diferença:** o que não está em `acesos` fica apagado. O quadro de agora substitui o anterior.
- `n` nicho, `l` lado (`F` ou `T`), `t` trecho (`M` moldura: o de cima e o de baixo; `B` só o de baixo), `c` cor em
  RGB hexadecimal (a intensidade vai na cor), `r` ritmo:
  - `F` fixo;
  - `P` piscando rápido: 0,25 s aceso, 0,25 s apagado;
  - `L` piscando lento: 1 s aceso, 1 s apagado.
  O tempo do ritmo é o relógio do aparelho, e todos os trechos com o mesmo ritmo piscam juntos.
- Nicho ou lado que o mapa não tem é ignorado.
- `seq` cresce a cada quadro da conexão; serve ao log e ao simulador.

A API manda um quadro logo depois de **todo** mapa (o aparelho apaga ao receber um mapa, porque os índices podem ter
mudado) e a cada mudança, sem esperar lote. Quando nada muda, vai só o batimento.

Como o aparelho desenha:

- **A fita do meio é de dois nichos:** o trecho de baixo de A1 é o de cima de B1. Se os dois acendem o mesmo LED, fica o
  maior de cada canal.
- **Teto de brilho:** se o maior canal da cor passa do `brilho`, a cor inteira desce na mesma proporção (o tom não
  muda). O teto de corrente escurece tudo na mesma proporção.
- `[primeiro, último]` pode vir em qualquer ordem.

### `batimento`: a cada 25 s sem outro evento

Dados `{}`. Todo evento (qualquer um) conta como notícia da API; comentário (`:`) não conta.

## Sem notícia

**70 s sem evento nenhum:** o aparelho apaga todos os nichos, mostra o sinal de sem conexão e tenta reconectar. Luz
velha é pior que luz apagada: não há "manter o último quadro" além disso.

**Carência da reconexão.** A API encerra o fluxo de tempos em tempos (a duração máxima, uma atualização dela). Quando o
fluxo cai estando conectado e com o mapa, o aparelho mantém o último mapa e o último quadro por até **10 s** enquanto
reconecta, sem o sinal de sem conexão, e nunca além dos 70 s desde o último evento. Uma falha seguida dentro da
carência não a renova. Ela acaba no mapa da conexão nova (que traz o quadro dela), no 401, na atualização ou no prazo:
então apaga como acima. Queda sem mapa, ou pelo cão de guarda, não tem carência.

## Sinais do próprio aparelho

Na saída 0: nos 3 primeiros LEDs (o canto da fita de cima, do lado do controlador) ou, os de conectando e de
conectou, na fita de cima inteira. O sinal só aparece quando os nichos estão apagados. Nada disso vem da API: o aparelho decide sozinho.

| Situação | Sinal |
| --- | --- |
| Modo de configuração (sem token) | Azul, pulsando devagar |
| Conectando ou sem notícia há 70 s | Âmbar: 4 bolinhas em maré pela fita de cima, de uma ponta à outra e de volta em 3,24 s (o carregando da web do DSLOG). A fita de cima vem do último mapa, guardado no aparelho; sem nenhum (ou com menos de 12 LEDs), 1 s aceso, 1 s apagado nos 3 primeiros LEDs |
| Acabou de conectar (o mapa chegou depois de um conectando à vista) | A fita de cima inteira pisca verde, rápido, por 1 s; sem fita de cima, os 3 primeiros LEDs. A reconexão de sempre, dentro da carência, não pisca |
| Atualizando o firmware | Ciano fixo |
| Conectado | Apagado |

A tela da placa (quando houver) mostra o mesmo por escrito, com o nome da rede de configuração e a senha dela.

## Atualização

O `.bin` vem de `GET {url}` sem token (o link é público, como o do agente de impressão), por HTTPS, gravado na outra
partição (`esp_https_ota`). Confere o `sha256` da imagem antes de trocar a partição (a imagem não é assinada). A
versão nova só é marcada boa depois de receber um `mapa`; se não conseguir em 5 minutos, volta à anterior.

## Os estados do nicho na luz

A tabela da seção 4 do estudo, com os estados da seção 3: LIVRE, RECEBENDO, COMPLETO e RETIDO. O pedido completo sai
do nicho para a mesa (a leitura da etiqueta do nicho no coletor o libera), e é lá que ele espera a nota e as etiquetas:
o nicho não espera etiqueta. A moldura (`M`) é só do que vale para um nicho por vez; os estados de vários nichos ao
mesmo tempo usam só o trecho de baixo (`B`).

| Estado | Lado da leitura (`F`) | Lado da embalagem (`T`) |
| --- | --- | --- |
| LIVRE | Apagado | Apagado |
| RECEBENDO (falta peça) | Apagado | Apagado |
| Ponha aqui (a última leitura, até a seguinte ou 30 s) | `M` branco `FFFFFF`, fixo | Apagado |
| Tire daqui (desfazer) | `M` âmbar `FF8C00`, `P` | Apagado |
| COMPLETO (leve para a mesa) | Apagado | `B` verde `00C853`, fixo |
| RETIDO (falta no fim da onda, pedido cancelado) | `B` vermelho `D50000`, `L` | `B` vermelho `D50000`, `L` |

Sem fita atrás (colmeia encostada na parede), o que é do lado `T` vai para o `F`. Quem decide isso é a API, pelo mapa.

O teste do web (acender nicho a nicho) manda um quadro com um nicho só, em `M` branco fixo, no lado escolhido.
