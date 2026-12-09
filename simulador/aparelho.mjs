#!/usr/bin/env node
// O aparelho da luz em software: pareia, abre o fluxo como o firmware e desenha a estante no terminal.
//
//   node simulador/aparelho.mjs --api http://localhost:5000 --codigo ABCD-2345   (pareia e guarda o token)
//   node simulador/aparelho.mjs                                                  (usa o token guardado)
//   node simulador/aparelho.mjs --api ... --token ...                            (token dado, nada guardado)
//
// O token fica em simulador/.token.json (fora do git). --sem-tela troca o desenho por uma linha por evento.

import { parseArgs } from 'node:util';
import { readFile, writeFile, rm } from 'node:fs/promises';
import { fileURLToPath } from 'node:url';
import { Aparelho, VERSAO, parear } from './lib/aparelho.mjs';
import { desenhar, fitaCima, limitesEfetivos } from './lib/desenho.mjs';
import { desenharTela } from './lib/terminal.mjs';

const ARQUIVO_TOKEN = fileURLToPath(new URL('./.token.json', import.meta.url));

const { values: a } = parseArgs({
  options: {
    api: { type: 'string' },
    codigo: { type: 'string' },
    token: { type: 'string' },
    versao: { type: 'string', default: VERSAO },
    'sem-tela': { type: 'boolean', default: false },
    ajuda: { type: 'boolean', short: 'h', default: false },
  },
});

if (a.ajuda) {
  console.log('Uso: node simulador/aparelho.mjs [--api URL] [--codigo ABCD-2345 | --token T] [--versao 0.1.0] [--sem-tela]');
  process.exit(0);
}

async function lerGuardado() {
  try {
    return JSON.parse(await readFile(ARQUIVO_TOKEN, 'utf8'));
  } catch {
    return null;
  }
}

let api = a.api;
let token = a.token;
let modulo = '';

if (a.codigo) {
  if (!api) {
    console.error('Falta --api (o endereço da API, ex.: http://localhost:5000).');
    process.exit(1);
  }
  const r = await parear({ api, codigo: a.codigo, versao: a.versao });
  if (!r.ok) {
    console.error(`Pareamento recusado (${r.status}): ${r.mensagem}`);
    process.exit(1);
  }
  token = r.token;
  modulo = r.dsModulo ?? '';
  await writeFile(ARQUIVO_TOKEN, `${JSON.stringify({ api, token, dsModulo: modulo }, null, 2)}\n`, { mode: 0o600 });
  console.log(`Pareado: ${modulo}. Token guardado em ${ARQUIVO_TOKEN}.`);
} else if (!token) {
  const guardado = await lerGuardado();
  if (!guardado?.token) {
    console.error('Sem token: pareie com --api URL --codigo ABCD-2345 (ou passe --token).');
    process.exit(1);
  }
  api ??= guardado.api;
  token = guardado.token;
  modulo = guardado.dsModulo ?? '';
}
if (!api) {
  console.error('Falta --api.');
  process.exit(1);
}

const aparelho = new Aparelho({ api, token, versao: a.versao });
const semTela = a['sem-tela'] || !process.stdout.isTTY;
let ultimaQueda = '';
let aviso = '';

const log = (texto) => {
  if (semTela) console.log(`${new Date().toISOString()} ${texto}`);
};
aparelho.on('estado', (e) => log(`estado: ${e}`));
aparelho.on('resposta', (s) => log(`fluxo respondeu ${s}`));
aparelho.on('evento', (tipo, dados) => log(`${tipo}${tipo === 'quadro' ? ` ${dados}` : ''}`));
aparelho.on('queda', (motivo, ms) => {
  ultimaQueda = `${motivo}; tenta em ${(ms / 1000).toFixed(1)} s`;
  log(`caiu: ${ultimaQueda}`);
});
aparelho.on('erro', (m) => log(`erro: ${m}`));
aparelho.on('atualizar', (regra, v) => {
  aviso = regra === 'ja'
    ? `abaixo da versão mínima (${v.minima}): o aparelho se atualizaria antes de acender`
    : `versão ${v.atual} publicada: o aparelho se atualizaria agora (quadro vazio)`;
  log(aviso);
});
aparelho.on('token-recusado', () => {
  console.error('\n401: token recusado (aparelho desconectado no web?). O aparelho voltaria ao modo de configuração.');
});

function linhaDeEstado(correnteMa) {
  const partes = [aparelho.estado];
  if (aparelho.quadro) partes.push(`seq ${aparelho.quadro.seq}`, `${aparelho.quadro.acesos.length} acesos`);
  if (aparelho.ultimoEvento) {
    const s = ((Date.now() - aparelho.ultimoEvento.em) / 1000).toFixed(1).replace('.', ',');
    partes.push(`último: ${aparelho.ultimoEvento.tipo} há ${s} s`);
  }
  partes.push(`~${correnteMa} mA`);
  if (aparelho.estado !== 'conectado' && ultimaQueda) partes.push(ultimaQueda);
  if (aviso) partes.push(aviso);
  return partes.join(' | ');
}

let tela = null;
if (!semTela) {
  process.stdout.write('\x1b[?25l\x1b[2J');
  const sair = () => {
    process.stdout.write('\x1b[?25h\n');
    process.exit(0);
  };
  process.on('SIGINT', sair);
  tela = setInterval(() => {
    const mapa = aparelho.podeAcender() ? aparelho.mapa : null;
    const mapaVisto = aparelho.mapa;
    const leds = mapaVisto ? mapaVisto.saidas.map((s) => s.leds) : [3];
    const { saidas, correnteMa } = desenhar({
      mapa,
      quadro: mapa ? aparelho.quadro : null,
      sinal: aparelho.sinal(),
      agoraMs: Date.now(),
      limites: limitesEfetivos(mapaVisto?.limites),
      leds,
      fitaCima: fitaCima(mapaVisto),
    });
    const linhas = desenharTela({
      mapa: mapaVisto,
      saidas,
      estado: { modulo: mapaVisto?.modulo || modulo, linha: linhaDeEstado(correnteMa) },
    });
    process.stdout.write(`\x1b[H${linhas.map((l) => `${l}\x1b[K`).join('\n')}\x1b[J`);
  }, 50);
}

const fim = await aparelho.rodar();
if (tela) {
  clearInterval(tela);
  process.stdout.write('\x1b[?25h\n');
}
if (fim === 'token-recusado' && !a.token) await rm(ARQUIVO_TOKEN, { force: true });
process.exit(fim === 'token-recusado' ? 2 : 0);
