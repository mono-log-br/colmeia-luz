# colmeia-luz

A luz da colmeia (put-to-light): a colmeia é uma estante de nichos onde o operador reparte as peças dos pedidos de
e-commerce, e a luz mostra em que nicho pôr ou de que nicho tirar. Este repositório tem o firmware do aparelho (um
ESP32 por módulo de estante, com fita de LED endereçável na borda de cada prateleira, na frente e atrás), um
simulador do aparelho em software, um servidor falso do protocolo, os testes e o CI.

O aparelho **só mostra**: não tem botão nem sensor de operação. Ele pareia uma vez com a API do saas (o sistema de
expedição da [mono.log](https://app.mono.log.br), que não está neste repositório) e daí em diante abre um fluxo de
eventos (HTTPS + SSE) e desenha o que chega. O contrato com a API está no [PROTOCOLO.md](PROTOCOLO.md); a montagem,
em [hardware/README.md](hardware/README.md).

Firmware, simulador e hardware são abertos (ver [Licença](#licença)). Tudo foi testado na placa do protótipo, uma
Waveshare ESP32-C6-LCD-1.47 (ver [O que foi testado](#o-que-foi-testado)).

## Por onde começar

- **Ver funcionando sem placa nem conta:** o [simulador](#simulador) (Node 22, sem dependências) pareia com um
  servidor falso do protocolo e desenha a estante no terminal.
  ```
  cd simulador
  node servidor-falso.mjs &                                   # http://127.0.0.1:5000, código ABCD-2345
  node aparelho.mjs --api http://localhost:5000 --codigo ABCD-2345
  ```
- **Montar o hardware:** [hardware/README.md](hardware/README.md) tem a ligação, a lista de peças, a corrente e a
  montagem de um módulo de estante.
- **Gravar o firmware:** compile com o ESP-IDF e grave pela USB ([Firmware](#firmware)). O firmware de
  desenvolvimento aceita `http://`, então a placa pode parear com o servidor falso rodando na sua máquina (o IP dela
  na rede como endereço da API, em "Avançado" na página de configuração). Os releases do GitHub trazem a imagem de
  produção, que só fala HTTPS e vem apontada para a API da mono.log (precisa de conta e de um código de pareamento
  gerado no web); para gravá-la numa placa nova, ver [Gravar um release](#gravar-um-release).
- **Falar com outra API:** o [PROTOCOLO.md](PROTOCOLO.md) descreve o pareamento, o fluxo de eventos, o mapa e os
  quadros; `simulador/servidor-falso.mjs` é uma implementação pequena dele para ler junto.

## Estrutura

```
PROTOCOLO.md                  o contrato com a API do saas (não muda sem mudar a API)
firmware/                     ESP-IDF v5.5, alvo esp32c6
  version.txt                 a versão (o único lugar dela; 0.1.0 = código 100)
  versao-minima.txt           a versão mínima que vai no colmeia-luz.json do release
  partitions.csv              4 MB: nvs, otadata, phy, ota_0, ota_1, nvs_keys (sem uso)
  sdkconfig.defaults          desenvolvimento (não queima eFuse nenhum)
  sdkconfig.defaults.producao produção: .bin só por HTTPS e log menor (sem assinatura, nada queima eFuse)
  main/                       app_main, a tela por estado (painel.c), o menu "Colmeia luz" (Kconfig)
  components/
    luz/                      a lógica pura, sem IDF (compila no host): leitor SSE, mapa e quadro, desenho
                              (ritmos, tetos, sinais), conexão e cão de guarda, regra de atualização, versão,
                              pareamento, formulário e pedidos do Bluetooth
    fita/                     as duas saídas de fita pelo RMT (codificador próprio, sem component manager)
    tela/                     ST7789 pelo esp_lcd, fontes 12x24 e 16x32 embutidas (Terminus, OFL), o símbolo da
                              mono.log, o QR (espressif/qrcode, do component manager), LED RGB da placa
    armazenamento/            Wi-Fi, endereço, token e senha da rede de configuração na NVS
    wifi/                     conexão com o galpão e o modo de configuração (rede mono-colmeia-xxxx + página, e
                              Bluetooth pelo protocomm)
    pareamento/               POST /api/AparelhoLuz/pareamento
    fluxo/                    o cliente SSE (esp_http_client + TLS com o bundle de certificados)
    quadro/                   o estado da luz e o laço de desenho a ~50 Hz
    atualizacao/              OTA (esp_https_ota, sha256, volta à anterior sem mapa em 5 min)
  testes/                     testes de unidade da lógica pura no host (make + gcc; cJSON copiado só aqui)
simulador/                    Node 22, sem dependências
  aparelho.mjs                o aparelho no terminal
  servidor-falso.mjs          o protocolo sem a API
  lib/                        leitor SSE, mapa/grade, desenho, regras, servidor, desenho no terminal
  testes/                     node --test
hardware/README.md            ligação, peças, montagem e corrente
hardware/completa/            placa e caixa da versão completa (KiCad, modelo 3D, custo); ainda sem rotear
hardware/minima/              placa barata de 4 canais com soquete para a controladora com tela, e caixa impressa em 3D
hardware/flexivel/            a placa mínima com entrada de 5 a 24 V; roteada, ainda sem orçamento
hardware/gerador/             scripts que geram os esquemáticos das três
hardware/LICENSE              CERN-OHL-P-2.0 (o hardware)
LICENSE                       MIT (firmware, simulador, scripts e documentação)
scripts/conferir-codificacao.sh   UTF-8 sem BOM e LF em todo arquivo
.github/workflows/            ci.yml (testes e compilação) e release.yml (por tag v*)
```

## Testes

```
make -C firmware/testes                 # lógica pura do firmware, gcc com ASan/UBSan
cd simulador && npm test                # simulador, inclusive contra o servidor falso
scripts/conferir-codificacao.sh         # UTF-8 sem BOM, LF
```

Os testes do host cobrem: o leitor SSE (CRLF/LF/CR, `data:` em várias linhas, `retry:`, comentários, evento
quebrado em pedaços arbitrários, evento grande demais); o mapa e o quadro (trechos fora da saída, nicho ou lado
desconhecido ignorado, quadro inválido apaga, quadro substitui o anterior); o desenho (acende exatamente os índices
`c` e `b`, `M` = cima e baixo, `B` = só baixo, fita do meio compartilhada, ritmos F/P/L em vários instantes, teto de
brilho mantendo o tom, teto de corrente proporcional, sinais nos 3 primeiros LEDs); a conexão (401, 404, espera 1,
2, 4, 8, 16, 30 s com sorteio de até 20%, `retry:`, 70 s sem evento apaga e derruba, carência de 10 s na reconexão, batimento conta); a regra de
atualização; a versão; o corpo e a resposta do pareamento; o formulário da página.

## Simulador

```
node simulador/servidor-falso.mjs                       # http://127.0.0.1:5000, código ABCD-2345
node simulador/aparelho.mjs --api http://localhost:5000 --codigo ABCD-2345
node simulador/aparelho.mjs                             # da segunda vez em diante (token em simulador/.token.json)
```

O simulador pareia (o token fica em `simulador/.token.json`, fora do git), abre o fluxo com os mesmos headers do
firmware, reconecta como ele (espera exponencial com sorteio, `retry:`, 404, 70 s) e desenha a estante no terminal:
cada fita é uma linha, cada nicho o vão entre duas fitas, a frente como quem lê e a trás espelhada como quem embala.
A grade sai dos códigos do mapa (A1, B3...). Embaixo, os 3 LEDs do sinal e a linha de estado (conectado, seq,
último evento, corrente estimada). `--sem-tela` troca o desenho por uma linha por evento. Com 401, apaga o token
guardado e sai com código 2 (o aparelho voltaria ao modo de configuração).

O servidor falso manda o mapa de 4 x 6 (5 fitas de 57 LEDs por lado, 3 de folga na ponta, ziguezague; a trás
começa no mesmo canto, como na API) e passa pelos estados da tabela do protocolo a cada `--quadro-ms`. O tamanho do módulo muda com
`--linhas`, `--colunas`, `--leds-por-nicho` e `--folga` (a bancada de 4 fitas de 36 LEDs por lado, sem folga, é
`--linhas 3 --colunas 4 --leds-por-nicho 9 --folga 0`, mais `--so-frente` se só a frente estiver ligada; nicho do roteiro que não existe no módulo é
ignorado pela placa). Em `http://localhost:5000/bancada` há uma página para escolher à mão o que acende (cor, lado,
trecho e ritmo de cada estado, e o teto de brilho), que vai na hora para a placa: serve para estudar as cores na fita
de verdade (rode com `--quadro-ms 0` para o roteiro não andar). Opções: `--so-frente` (colmeia
encostada na parede: o que é de trás vai para a frente), `--desligado` (404), `--duracao-max-s N` (encerra a
conexão, como a duração máxima da API), `--retry-ms N`, `--batimento-ms N`, e `--bin arquivo.bin --versao-atual N
--versao-minima N` para publicar uma versão e servir o `.bin` (testar a atualização na placa). Também serve para a
placa: use o IP da máquina na rede como endereço da API na página de configuração (o firmware de desenvolvimento
aceita `http://`).

## Firmware

Precisa do ESP-IDF v5.5.x (o CI usa a v5.5.1).

```
cd firmware
idf.py set-target esp32c6        # só na primeira vez (o sdkconfig.defaults já diz esp32c6)
idf.py menuconfig                # "Colmeia luz": pinos, tetos, tela (opcional)
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

### Gravar um release

Cada release (tag `vX.Y.Z`) traz a imagem de produção e os arquivos da primeira gravação pela USB. Com o
[esptool](https://github.com/espressif/esptool) (`pip install esptool`) e o `jq`, na pasta dos arquivos baixados:

```
esptool.py --chip esp32c6 -p /dev/ttyACM0 -b 460800 write_flash \
  $(jq -r '.flash_files | to_entries | map("\(.key) \(.value | split("/") | last)") | join(" ")' flasher_args.json)
```

O `flasher_args.json` diz o deslocamento de cada arquivo (bootloader, tabela de partições, `ota_data_initial.bin` e
`colmeia-luz.bin`). Depois da primeira gravação, as atualizações vêm pela rede.

### Primeira configuração

1. Ligue a placa. Sem token, ela abre a rede **mono-colmeia-xxxx** (fim do MAC) com uma senha WPA2 de 8 letras
   minúsculas sorteada na primeira vez. O nome e a senha aparecem no log serial e na tela, na página "Pelo
   celular" (um toque curto no BOOT). O sinal da fita é azul pulsando.
2. No celular, entre nessa rede: a página de configuração abre sozinha (portal cativo: o aparelho responde todo
   DNS com o próprio endereço e redireciona qualquer página para a dele). Se não abrir, abra **http://192.168.4.1**.
3. Escolha o Wi-Fi do galpão (ou digite o nome), a senha e o código de pareamento gerado no web (tela Luzes da
   colmeia, vale 15 minutos). O topo da página diz com que servidor ele vai parear. Em "Avançado" fica o endereço
   da API (padrão `https://app.mono.log.br`); o aparelho guarda o do último pareamento, e um endereço fora do padrão
   (um servidor de teste) aparece em laranja, com o "Avançado" já aberto.
4. O aparelho conecta, pareia e reinicia; um erro (o `detail` da API, Wi-Fi errado) aparece na página.

**Por Bluetooth.** No mesmo modo de configuração, o aparelho aceita tudo isso por Bluetooth LE, sem trocar a rede do
celular. É o caminho do coletor da mono.log; o contrato está no
[PROTOCOLO.md](PROTOCOLO.md#configuração-por-bluetooth). O QR da tela traz o fim do nome do aparelho e a senha da rede
de configuração, que é também a prova de posse da sessão cifrada. A página e o Bluetooth ficam ligados juntos, e vale
o primeiro que pedir. Fora do modo de configuração o Bluetooth não liga. O `sdkconfig.defaults` é que o habilita: com
um `sdkconfig` de antes dele, apague o arquivo e compile de novo.

Para voltar ao modo de configuração: segure o **BOOT 5 s** com a placa já ligada (segurar o BOOT enquanto liga a
placa a põe no modo de gravação do ROM, não no de configuração). Com o aparelho já pareado, a página aceita o código
em branco para só trocar o Wi-Fi ou a API. Um 401 no fluxo (desconectado no web) apaga o token e volta ao modo de
configuração sozinho.

No modo de configuração, cada **toque curto no BOOT** passa à página seguinte da tela:

1. **QR**, para o coletor.
2. **Pelo celular:** a rede, a senha e o endereço da página. É a primeira se o Bluetooth não ligar.
3. **Aparelho:** o fim do nome da placa, a versão, o módulo em que ela está, o Wi-Fi e o servidor gravados.
4. **Testar fitas:** o teste das fitas (abaixo), que roda enquanto a página está aberta.

Fora dele, as páginas são outras:

1. **Principal:** o estado (Conectado, Conectando, Sem conexão), o que falta (o Wi-Fi ou o servidor), o endereço
   do servidor e o módulo.
2. **Rede:** o Wi-Fi, o sinal, o IP e há quanto tempo o servidor respondeu.
3. **Aparelho:** o fim do nome da placa, a versão e o módulo.
4. **Demo** (só com um mapa) e 5. **Testar fitas:** rodam enquanto a página está aberta. Nelas o quadro da API não
   aparece (o fluxo segue conectado).

A Rede e o Aparelho voltam sozinhas para a principal depois de 1 minuto; a demo e o teste ficam até o próximo toque.

- **Demo:** um nicho aceso corre na diagonal pela grade do mapa atual, quica nas bordas e troca de cor a cada batida;
  quando acerta um canto em cheio, a colmeia inteira acende por um passo. Sem mapa, é pulada.
- **Teste das fitas:** todos os LEDs das duas saídas em vermelho, verde e azul puros, 1 s cada. Não usa o mapa, então
  serve antes do pareamento, com a placa ainda no modo de configuração (a última página). Vai até o máximo do
  firmware (300 LEDs por saída) e respeita os tetos de brilho e de corrente, por isso fica fraco com um teto de corrente
  baixo. O que procurar:

| O que se vê | Onde procurar |
| --- | --- |
| Tudo apagado de um LED em diante | O fio de dados entre ele e o anterior, ou um dos dois queimado |
| Uma saída inteira apagada | O dado dela (GPIO 2 na frente, 3 atrás), a entrada da fita (DIN, não DOUT) ou os 5 V |
| Um LED sem uma das cores | Esse LED: o canal queimou |
| As três cores na ordem errada em toda a fita | Fita de outra ordem de cor (não GRB) |
| Cores piscando ou ao acaso | GND não comum entre a placa e a fonte, ou mau contato no dado |
| Fica mais fraco ou puxa para o vermelho no fim da fita | Queda nos 5 V: alimente também pela outra ponta |

### Sinais

Na saída 0: azul pulsando nos 3 primeiros LEDs = configuração; 4 bolinhas âmbar em maré pela fita de cima =
conectando ou sem notícia há 70 s (antes do primeiro mapa, âmbar 1 s / 1 s nos 3 primeiros LEDs); a fita de cima inteira piscando verde por 1 s = acabou de conectar (não na reconexão de
sempre, dentro da carência); ciano nos 3 primeiros = atualizando; apagado = conectado. A fita de cima sai do mapa (do LED 0 ao último trecho de cima que não
é fita do meio) e fica guardada na NVS. A tela mostra o mesmo por escrito, com o símbolo da mono.log no canto, nas
páginas da [primeira configuração](#primeira-configuração), redesenhadas a cada 2 s. O sinal é ótimo a partir de
-55 dBm, bom até -67, regular até -75 e fraco abaixo. Texto comprido quebra nas palavras. As fontes são a Terminus em
negrito, 12x24 e 16x32 (`scripts/gerar-fonte.py` gera o `fonte.c` dos BDF dela; licença em
`firmware/components/tela/OFL-terminus.txt`). O LED RGB da placa fica apagado (o firmware o apaga no boot, porque
ele guarda a última cor), e a luz de fundo da tela vai a 30% (`COLMEIA_TELA_BRILHO`).

### Pinos da placa do protótipo (Waveshare ESP32-C6-LCD-1.47)

Todos no Kconfig (menu "Colmeia luz"), conferidos na placa do protótipo.

| Função | GPIO | Situação |
| --- | --- | --- |
| Tela MOSI / SCLK / CS / DC / RST / BL | 6 / 7 / 14 / 15 / 21 / 22 | conferido na placa |
| LED RGB da placa (WS2812) | 8 | conferido na placa |
| Botão BOOT | 9 | conferido na placa |
| Cartão SD (CS / MISO) | 4 / 5 | não usados (o SD divide o SPI da tela) |
| **Saída 0, frente** | **2** | GPIO do conector, conferido na placa |
| **Saída 1, trás** | **3** | GPIO do conector, conferido na placa |

A tela é usada deitada (320 x 172, troca X/Y, espelho Y, deslocamento Y de 34, cores invertidas), com o USB-C à
esquerda; a orientação foi conferida na placa (com espelho X saía de cabeça para baixo). A definição do TinyGo diz
que a placa tem 8 MB de flash (ESP32-C6FH8); a tabela de partições usa 4 MB, o que funciona com as duas.

O C6 tem só 2 canais RMT de transmissão, um por saída; o LED da placa é escrito bit a bit (~30 µs com as interrupções
desligadas, só no boot, para apagá-lo). O RMT do C6 não tem DMA: cada canal fica com o bloco de 48 símbolos e é
reabastecido por interrupção. Se o Wi-Fi causar cintilação na fita, este é o primeiro lugar a olhar.

### Atualização pela rede

`partitions.csv` tem duas partições de aplicativo. Quando o mapa traz `versao`: abaixo da mínima, o aparelho não
acende nicho nenhum e se atualiza já; abaixo da atual, se atualiza quando chega um quadro sem nada aceso. Baixa o
`.bin` de `{endereço}{url}` sem token, confere o sha256 do mapa antes de trocar a partição (a imagem não é
assinada; ver Produção), e reinicia. A imagem nova só vira válida quando recebe um `mapa`; sem isso em 5 min
(`CONFIG_COLMEIA_ROLLBACK_MS`) ela se marca inválida e o bootloader volta à anterior
(`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`). Uma atualização que falha só é tentada de novo depois de 30 min.

### Release e publicação

Para lançar a versão `X.Y.Z`: mude `firmware/version.txt` (e `firmware/versao-minima.txt`, se for o caso), faça o
commit e crie a tag `vX.Y.Z`. O `release.yml` compila a imagem de **produção** (sem assinatura) e anexa ao release
`colmeia-luz.bin`, `colmeia-luz.json` (`{versao, versaoCodigo, versaoMinima, sha256}`) e os arquivos da primeira
gravação (bootloader, tabela de partições).

A publicação no servidor da API **não é automática**. Passo manual: baixar `colmeia-luz.bin` e `colmeia-luz.json`
do release, conferir o sha256 (`sha256sum colmeia-luz.bin`), copiá-los para onde a API serve o `/colmeia-luz.bin`
público e só então atualizar na API a versão publicada, a mínima e o
sha256 que vão no `mapa`. Nessa ordem: a API não pode anunciar um `.bin` que ainda não está lá.

### Produção (sem assinatura)

A imagem de produção é a de desenvolvimento com o `sdkconfig.defaults.producao` por cima: o `.bin` da atualização só
vem por HTTPS e o log fica em WARN. **Não há secure boot, flash encryption nem NVS cifrada**, e nada queima eFuse: a
placa de produção continua gravando pela USB, como a da bancada. Decisão do dono: o aparelho só acende luz, e a
assinatura (queima irreversível dos eFuses e o risco de perder a chave e não atualizar mais as placas) não compensa.

O que isso deixa aberto, aceito: quem tem a placa na mão pode gravar outro firmware nela e ler da flash a senha do
Wi-Fi e o token do aparelho (com o token, só lê o mapa e os quadros daquele módulo; o web desconecta o aparelho).
Pela rede, a imagem só troca se o sha256 bater com o que a API manda no mapa, por HTTPS.

- Compilar: `idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.producao" build` (apague o
  `sdkconfig` antes, se já houver um de desenvolvimento).
- A partição `nvs_keys` continua na tabela, sem uso, para a tabela não mudar se um dia a NVS cifrada voltar.

## O que foi testado

- **Na sessão, a cada mudança:** os testes do host (`make -C firmware/testes`) e os do simulador (`npm test`,
  inclusive contra o servidor falso por HTTP), o simulador de ponta a ponta contra o servidor falso, e a conferência
  de codificação.
- **Na placa do protótipo (Waveshare ESP32-C6-LCD-1.47), com o ESP-IDF v5.5.1:** o boot, a tela em todos os estados,
  o LED da placa apagado, a rede e a página de configuração (iPhone e Android), a conexão no Wi-Fi, o pareamento, o
  fluxo de eventos com a API de verdade (TLS), as fitas nas duas saídas, a OTA com a volta à anterior e o tempo entre
  a leitura e a luz.
- **A configuração por Bluetooth, na mesma placa, com um cliente de teste no PC:** a sessão cifrada, a senha errada
  recusada, o QR lido na tela, a lista de redes, o código errado seguido do certo e o pareamento com a API de verdade, com o Wi-Fi já
  gravado. A menor memória livre foi de 88 KB. Falta testar com um aparelho Android e mandando um Wi-Fi novo.

## Licença

- **Firmware, simulador, scripts e documentação:** [MIT](LICENSE).
- **Hardware** (`hardware/`: ligação, lista de peças, dimensionamento e montagem): [CERN-OHL-P-2.0](hardware/LICENSE),
  a licença de hardware aberto permissiva do CERN.
- **De terceiros, com a licença deles junto:** o cJSON em `firmware/testes/cjson/` (MIT,
  [LICENSE](firmware/testes/cjson/LICENSE)) e as fontes Terminus embutidas em `firmware/components/tela/fonte.c`
  (SIL Open Font License 1.1, [OFL-terminus.txt](firmware/components/tela/OFL-terminus.txt)). O `espressif/qrcode` é baixado na compilação
  (Apache 2.0).
- **Marca:** as licenças acima cobrem o código e os documentos, não a marca. O nome mono.log e o símbolo dela
  (desenhado na tela por `firmware/components/tela/tela.c`) não podem identificar outro produto nem uma versão
  modificada sem autorização; quem distribuir uma versão modificada tira o símbolo da tela.

Contribuições entram com as mesmas licenças.
