# colmeia-luz

A luz da colmeia (put-to-light): a colmeia é uma estante de nichos onde o operador reparte as peças dos pedidos de
e-commerce, e a luz mostra em que nicho pôr ou de que nicho tirar. Este repositório tem o firmware do aparelho (um
ESP32 por módulo de estante, com fita de LED endereçável na borda de cada prateleira, na frente e atrás), um
simulador do aparelho em software, um servidor falso do protocolo, os testes e o CI.

O aparelho **só mostra**: não tem botão nem sensor de operação. Ele pareia uma vez com a API do saas e daí em diante
abre um fluxo de eventos (HTTPS + SSE) e desenha o que chega. O contrato com a API está no
[PROTOCOLO.md](PROTOCOLO.md); a montagem, em [hardware/README.md](hardware/README.md).

## Estrutura

```
PROTOCOLO.md                  o contrato com a API do saas (não muda sem mudar a API)
firmware/                     ESP-IDF v5.5, alvo esp32c6
  version.txt                 a versão (o único lugar dela; 0.1.0 = código 100)
  versao-minima.txt           a versão mínima que vai no colmeia-luz.json do release
  partitions.csv              4 MB: nvs, otadata, phy, ota_0, ota_1, nvs_keys
  sdkconfig.defaults          desenvolvimento (não queima eFuse nenhum)
  sdkconfig.defaults.producao produção: secure boot v2, flash encryption, NVS cifrada (IRREVERSÍVEL)
  main/                       app_main, a tela por estado (painel.c), o menu "Colmeia luz" (Kconfig)
  components/
    luz/                      a lógica pura, sem IDF (compila no host): leitor SSE, mapa e quadro, desenho
                              (ritmos, tetos, sinais), conexão e cão de guarda, regra de atualização, versão,
                              pareamento e formulário
    fita/                     as duas saídas de fita pelo RMT (codificador próprio, sem component manager)
    tela/                     ST7789 pelo esp_lcd, fonte 8x16 embutida, LED RGB da placa
    armazenamento/            Wi-Fi, endereço, token e senha da rede de configuração na NVS
    wifi/                     conexão com o galpão e o modo de configuração (rede COLMEIA-XXXX + página)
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

O servidor falso manda o mapa de 4 x 6 (5 fitas de 57 LEDs por lado, 3 de folga na ponta, ziguezague, trás
espelhada) e passa pelos estados da tabela do protocolo a cada `--quadro-ms`. Opções: `--so-frente` (colmeia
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

### Primeira configuração

1. Ligue a placa. Sem token, ela abre a rede **COLMEIA-XXXX** (fim do MAC) com uma senha WPA2 sorteada na primeira
   vez; o nome e a senha aparecem na tela da placa e no log serial. O sinal da fita é azul pulsando.
2. No celular, entre nessa rede e abra **http://192.168.4.1**.
3. Escolha o Wi-Fi do galpão (ou digite o nome), a senha e o código de pareamento gerado no web (tela Luzes da
   colmeia, vale 15 minutos). Em "Avançado" fica o endereço da API (padrão `https://app.mono.log.br`).
4. O aparelho conecta, pareia e reinicia; um erro (o `detail` da API, Wi-Fi errado) aparece na página.

Para voltar ao modo de configuração: segure o **BOOT 5 s** com a placa já ligada (segurar o BOOT enquanto liga a
placa a põe no modo de gravação do ROM, não no de configuração). Com o aparelho já pareado, a página aceita o código
em branco para só trocar o Wi-Fi ou a API. Um 401 no fluxo (desconectado no web) apaga o token e volta ao modo de
configuração sozinho.

### Sinais

Nos 3 primeiros LEDs da saída 0 (a folga da ponta da fita de cima, do lado do controlador) e no LED RGB da placa:
azul pulsando = configuração; âmbar 1 s / 1 s = conectando ou sem notícia há 70 s; ciano = atualizando; apagado =
conectado. A tela mostra o mesmo por escrito.

### Pinos da placa do protótipo (Waveshare ESP32-C6-LCD-1.47)

Todos no Kconfig (menu "Colmeia luz"). **Conferir no esquema da Waveshare antes de ligar a fita**: a wiki da
Waveshare não estava acessível na sessão que escreveu isto; os pinos da tela, do LED e do botão batem com a
definição da placa no TinyGo (`board_waveshare-esp32c6-lcd-1.47.go`), que cita o esquema.

| Função | GPIO | Situação |
| --- | --- | --- |
| Tela MOSI / SCLK / CS / DC / RST / BL | 6 / 7 / 14 / 15 / 21 / 22 | conferido no TinyGo |
| LED RGB da placa (WS2812) | 8 | conferido no TinyGo |
| Botão BOOT | 9 | conferido no TinyGo |
| Cartão SD (CS / MISO) | 4 / 5 | não usados (o SD divide o SPI da tela) |
| **Saída 0, frente** | **2** | escolha deste repositório: GPIO do conector, conferir |
| **Saída 1, trás** | **3** | escolha deste repositório: GPIO do conector, conferir |

A tela é usada deitada (320 x 172, troca X/Y, espelho X, deslocamento Y de 34, cores invertidas): a orientação e o
deslocamento também precisam ser vistos na placa (Kconfig). A definição do TinyGo diz que a placa tem 8 MB de flash
(ESP32-C6FH8); a tabela de partições usa 4 MB, o que funciona com as duas.

O C6 tem só 2 canais RMT de transmissão, um por saída; o LED da placa é escrito bit a bit (~30 µs com as interrupções
desligadas, só quando a cor muda). O RMT do C6 não tem DMA: cada canal fica com o bloco de 48 símbolos e é
reabastecido por interrupção. Se o Wi-Fi causar cintilação na fita, este é o primeiro lugar a olhar.

### Atualização pela rede

`partitions.csv` tem duas partições de aplicativo. Quando o mapa traz `versao`: abaixo da mínima, o aparelho não
acende nicho nenhum e se atualiza já; abaixo da atual, se atualiza quando chega um quadro sem nada aceso. Baixa o
`.bin` de `{endereço}{url}` sem token, confere o sha256 do mapa antes de trocar a partição (e, em produção, a
assinatura, pelo próprio IDF), e reinicia. A imagem nova só vira válida quando recebe um `mapa`; sem isso em 5 min
(`CONFIG_COLMEIA_ROLLBACK_MS`) ela se marca inválida e o bootloader volta à anterior
(`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`). Uma atualização que falha só é tentada de novo depois de 30 min.

### Release e publicação

Para lançar a versão `X.Y.Z`: mude `firmware/version.txt` (e `firmware/versao-minima.txt`, se for o caso), faça o
commit e crie a tag `vX.Y.Z`. O `release.yml` compila a imagem de **produção** assinada e anexa ao release
`colmeia-luz.bin`, `colmeia-luz.json` (`{versao, versaoCodigo, versaoMinima, sha256}`) e os arquivos da primeira
gravação (bootloader, tabela de partições).

A publicação no servidor da API **não é automática**. Passo manual: baixar `colmeia-luz.bin` e `colmeia-luz.json`
do release, conferir o sha256 (`sha256sum colmeia-luz.bin`), copiá-los para onde a API serve o `/colmeia-luz.bin`
público (como o instalador do agente de impressão) e só então atualizar na API a versão publicada, a mínima e o
sha256 que vão no `mapa`. Nessa ordem: a API não pode anunciar um `.bin` que ainda não está lá.

### Produção (secure boot, flash encryption, NVS cifrada)

> **Atenção: irreversível.** A primeira vez que uma placa liga com uma imagem feita com o
> `sdkconfig.defaults.producao`, o bootloader **queima eFuses**: liga o secure boot v2 com a chave pública da
> assinatura, cifra a flash (modo release) e gera a chave HMAC da NVS. Depois disso a placa só aceita imagens
> assinadas com a mesma chave, não aceita mais gravação comum pela serial e não volta a ser placa de
> desenvolvimento. Use uma placa separada para isso; nunca a de desenvolvimento.

- Compilar: `idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.producao" build` (apague o
  `sdkconfig` antes, se já houver um de desenvolvimento).
- A tabela de partições vai para 0xC000 (o bootloader com secure boot e flash encryption passa de 0x8000).
- A chave de assinatura (RSA 3072, secure boot v2) **não fica no repositório**. Gerar uma vez:
  `espsecure.py generate_signing_key --version 2 --scheme rsa3072 chave-assinatura.pem`, guardar o conteúdo no
  segredo `FIRMWARE_CHAVE_ASSINATURA` do repositório no GitHub e numa cópia fora do GitHub (cofre do dono). **Perder a
  chave é não conseguir mais atualizar as placas de produção.** O CI a escreve em `firmware/chave-assinatura.pem`
  só durante a compilação (o `.gitignore` barra o arquivo).
- Com secure boot, o `idf.py flash` não grava o bootloader: na primeira gravação use `idf.py bootloader-flash` e
  depois `idf.py flash` (ou os arquivos do release com o `esptool.py` e o `flasher_args.json`).
- A NVS cifrada usa o esquema do HMAC (`CONFIG_NVS_SEC_KEY_PROTECT_USING_HMAC`, bloco de eFuse 0); a partição
  `nvs_keys` fica na tabela para o esquema por flash encryption, se um dia for preciso trocar.

## O que foi testado e o que não foi

- **Rodou e passou na sessão que escreveu isto:** os testes do host (`make -C firmware/testes`) e os do simulador
  (`npm test`, inclusive contra o servidor falso por HTTP), o simulador de ponta a ponta contra o servidor falso, e a
  conferência de codificação.
- **Não foi compilado com o ESP-IDF** (não havia IDF na máquina): o código dos componentes do IDF foi escrito pelas
  APIs da v5.5 e conferido só quanto à sintaxe C com cabeçalhos simulados. A primeira compilação de verdade é a do
  CI.
- **Nada foi testado em placa:** pinos, orientação da tela, temporização do LED da placa, cintilação da fita com o
  Wi-Fi, a página de configuração no celular, TLS com a API, OTA e a volta à anterior, secure boot e flash
  encryption. O alvo de menos de 300 ms entre a leitura e a luz ainda precisa ser medido.

## Licença

Ainda não há: a licença é decisão pendente do dono do repositório. Até lá, nada aqui tem licença de uso concedida.
(O cJSON em `firmware/testes/cjson/` é de terceiros, MIT, com a licença dele junto.)
