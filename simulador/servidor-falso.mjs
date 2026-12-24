#!/usr/bin/env node
// Servidor falso do protocolo da luz, para o simulador e para o firmware sem a API.
//
//   node simulador/servidor-falso.mjs [--porta 5000] [--codigo ABCD-2345] [--token token-falso-de-teste]
//        [--quadro-ms 3000] [--batimento-ms 25000] [--duracao-max-s 0] [--retry-ms N] [--so-frente]
//        [--desligado] [--bin caminho.bin --versao-atual 101 --versao-minima 100 --sha256 ...]
//        [--linhas 4] [--colunas 6] [--leds-por-nicho 9] [--folga 3]
//
// O módulo tem "linhas" x "colunas" nichos, linhas + 1 fitas por lado em ziguezague, cada fita com "folga" LEDs
// sem nicho no começo e "leds-por-nicho" LEDs por nicho; as de trás começam no mesmo canto da estante. Ajuste à
// bancada: 4 fitas de 36 LEDs por lado, sem folga, são --linhas 3 --colunas 4 --leds-por-nicho 9 --folga 0 (mais
// --so-frente se só a frente estiver ligada).
//
// Para a placa, use o IP desta máquina na rede como endereço da API na página de configuração
// (http://192.168.x.y:5000) e o código acima.

import { parseArgs } from 'node:util';
import { createHash } from 'node:crypto';
import { readFile } from 'node:fs/promises';
import { networkInterfaces } from 'node:os';
import { CENARIO, criarServidorFalso } from './lib/servidor.mjs';

const { values: a } = parseArgs({
  options: {
    porta: { type: 'string', default: '5000' },
    codigo: { type: 'string', default: 'ABCD-2345' },
    token: { type: 'string', default: 'token-falso-de-teste' },
    'quadro-ms': { type: 'string', default: '3000' },
    'batimento-ms': { type: 'string', default: '25000' },
    'duracao-max-s': { type: 'string', default: '0' },
    'retry-ms': { type: 'string' },
    'so-frente': { type: 'boolean', default: false },
    desligado: { type: 'boolean', default: false },
    linhas: { type: 'string', default: '4' },
    colunas: { type: 'string', default: '6' },
    'leds-por-nicho': { type: 'string', default: '9' },
    folga: { type: 'string', default: '3' },
    bin: { type: 'string' },
    'versao-atual': { type: 'string' },
    'versao-minima': { type: 'string' },
    ajuda: { type: 'boolean', short: 'h', default: false },
  },
});

if (a.ajuda) {
  console.log('Ver o cabeçalho de simulador/servidor-falso.mjs e o README.');
  process.exit(0);
}

let versao = null;
if (a.bin) {
  const bin = await readFile(a.bin);
  versao = {
    atual: Number(a['versao-atual'] ?? 101),
    minima: Number(a['versao-minima'] ?? 100),
    url: '/colmeia-luz.bin',
    sha256: createHash('sha256').update(bin).digest('hex'),
  };
}

const falso = criarServidorFalso({
  codigo: a.codigo,
  token: a.token,
  quadroMs: Number(a['quadro-ms']),
  batimentoMs: Number(a['batimento-ms']),
  duracaoMaxMs: Number(a['duracao-max-s']) * 1000,
  retryMs: a['retry-ms'] !== undefined ? Number(a['retry-ms']) : null,
  soFrente: a['so-frente'],
  desligado: a.desligado,
  versao,
  arquivoBin: a.bin ?? null,
  linhas: Number(a.linhas),
  colunas: Number(a.colunas),
  ledsPorNicho: Number(a['leds-por-nicho']),
  folga: Number(a.folga),
});

const base = await falso.escutar(Number(a.porta));
const ips = Object.values(networkInterfaces())
  .flat()
  .filter((i) => i && i.family === 'IPv4' && !i.internal)
  .map((i) => `http://${i.address}:${new URL(base).port}`);
console.log(`Servidor falso em ${base}${ips.length ? ` (na rede: ${ips.join(', ')})` : ''}`);
console.log(`Código de pareamento: ${a.codigo}   token: ${a.token}`);
console.log(`Cenário: ${CENARIO.length} quadros, um a cada ${a['quadro-ms']} ms${versao ? `; versão publicada ${versao.atual}` : ''}`);
falso.servidor.on('request', (req) => {
  if (req.url.startsWith('/api/')) console.log(new Date().toISOString(), req.method, req.url, req.headers['x-aparelho-versao'] ?? '');
});
process.on('SIGINT', async () => {
  await falso.fechar();
  process.exit(0);
});
