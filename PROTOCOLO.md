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

- `200`: `{ "token": "...", "dsCliente": "...", "dsGalpao": "...", "dsModulo": "C1" }`. `dsModulo` é o nome para mostrar, o da
  colmeia: quem usa não vê módulos (o segundo módulo em diante de uma colmeia vem como "C1 (2)"). O aparelho grava o
  token na NVS e passa a abrir o fluxo.
- `400` (ProblemDetails, `detail` com o motivo): código errado ou vencido. A página mostra o `detail`.
- `429`: tentativas demais do mesmo IP. A página pede para esperar.

O código é aceito com ou sem hífen, em minúsculas ou maiúsculas.

## Configuração por Bluetooth

No modo de configuração, além da página, o aparelho aceita por Bluetooth LE o Wi-Fi, o endereço da API e o código. É o
caminho do coletor. O pareamento com a API é o mesmo de cima, e o token não passa por aqui. Fora desse modo o Bluetooth
fica desligado.

**O QR da tela** diz com quem falar: `LUZ:E3B4:ABCDEFGH`, o fim do nome do aparelho (`mono-colmeia-e3b4`) e a senha da
rede de configuração. Os dois vêm em maiúsculas, para o QR ficar pequeno: quem lê os volta para minúsculas.

**Conexão.** O aparelho se anuncia com o nome da rede de configuração e aceita uma conexão por vez. O serviço é
`6d6f6e6f-ffff-4c75-8a7a-636f6c6d6569`, e os pontos são características dele: escreve-se o pedido e lê-se a resposta na
mesma característica.

| Ponto | Característica | O que é |
| --- | --- | --- |
| `prov-session` | `6d6fff51-ffff-4c75-8a7a-636f6c6d6569` | Abre a sessão cifrada |
| `proto-ver` | `6d6fff52-ffff-4c75-8a7a-636f6c6d6569` | A versão, sem cifra: `{"prov":{"ver":"v1.1","sec_ver":1,"cap":[]},"mono":{"ver":1}}` |
| `mono` | `6d6fff53-ffff-4c75-8a7a-636f6c6d6569` | Os pedidos abaixo, cifrados |

A sessão é a **segurança 1** do `protocomm` do ESP-IDF (X25519 e AES-CTR), com a senha do QR como prova de posse. Com a
senha errada, o aparelho derruba a conexão. É o que as bibliotecas de provisionamento da Espressif falam, mas o Wi-Fi vai pelo
`mono`, não pelos pontos `prov-scan` e `prov-config` delas, que aqui não existem.

**Os pedidos do `mono`**, em JSON, com até 512 bytes em cada sentido:

| Pedido | Resposta |
| --- | --- |
| `{"op":"info"}` | `{"versao":"0.1.0","placa":"ESP32-C6-LCD-1.47","modulo":"C1","ssid":"...","api":"https://app.mono.log.br"}`. `modulo` vem vazio sem pareamento. A senha do Wi-Fi nunca é devolvida |
| `{"op":"redes"}` | `{"buscando":false,"redes":[{"ssid":"...","rssi":-52}]}`: as redes que o aparelho enxerga (só 2,4 GHz), da mais forte para a mais fraca, sem repetir, até onde couber |
| `{"op":"redes","deNovo":true}` | O mesmo, depois de pedir outra busca: `buscando` vem `true` e a lista, vazia; pergunte de novo a cada segundo |
| `{"op":"configurar","ssid":"...","senha":"...","api":"https://app.mono.log.br","codigo":"ABCD-2345"}` | Um estado |
| `{"op":"estado"}` | Um estado |

- **`configurar`:** sem `ssid`, fica o Wi-Fi que o aparelho já tem; sem `api`, a que ele já tem; sem `codigo`, só serve
  a um aparelho já pareado, que guarda o token.
- **Estado:** `{"estado":"parado|trabalhando|erro|pronto","mensagem":""}`. Depois do `configurar`, pergunte a cada
  segundo até `erro` (a `mensagem` diz o motivo, e dá para mandar outro `configurar`) ou `pronto`. O aparelho só grava
  no `pronto`, e reinicia uns 5 s depois, o que derruba a conexão.
- Pedido que não é JSON, com `op` desconhecida ou com um campo comprido demais: estado `erro`.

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
  "dsModulo": "C1",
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

A tela da placa (quando houver) mostra o mesmo por escrito e, no modo de configuração, o QR.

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
