# Instruções para o Claude

- Tudo em português: documentação, comentários, nomes de funções, variáveis e arquivos (como no saas).
- Todo arquivo é UTF-8 sem BOM e com LF (`.editorconfig`); `scripts/conferir-codificacao.sh` confere e o CI falha.
- O [PROTOCOLO.md](PROTOCOLO.md) é contrato com a API do saas (`api/ColmeiaLuz/` lá): não mude o formato aqui sem a
  mudança correspondente na API. Achou problema nele, diga ao usuário.
- Lógica nova vai para `firmware/components/luz/` (C puro, sem IDF), com teste em `firmware/testes/`; os componentes
  do IDF só ligam a lógica ao hardware. O simulador (`simulador/lib/`) repete as mesmas regras: mudou uma, mude a
  outra.
- Antes de cada commit rode `make -C firmware/testes` e `cd simulador && npm test` (segundos). O firmware só
  compila no CI (ESP-IDF v5.5.1); diga ao usuário o que rodou e o que ficou para o CI.
- Versão só em `firmware/version.txt`.
- Nada de dado de cliente (nome, marca, códigos, quantidades): exemplos são inventados.
- Nada de secure boot, flash encryption ou NVS cifrada (queimam eFuse): o dono decidiu que o aparelho, que só
  acende luz, fica sem assinatura (ver a seção Produção do README).
- Catástrofe (VPS perdida ou invadida, ninguém da equipe disponível)? Siga o
  [CONTINUIDADE.md](https://github.com/mono-log-br/infra/blob/main/CONTINUIDADE.md) do infra.
