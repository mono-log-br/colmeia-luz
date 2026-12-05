import { test } from 'node:test';
import assert from 'node:assert/strict';
import { LeitorSse } from '../lib/sse.mjs';

function ler(pedacos, opcoes = {}) {
  const eventos = [];
  const retries = [];
  const leitor = new LeitorSse({ aoEvento: (t, d) => eventos.push([t, d]), aoRetry: (ms) => retries.push(ms), ...opcoes });
  for (const p of pedacos) leitor.alimentar(p);
  return { eventos, retries, leitor };
}

const FLUXO =
  ': oi\r\nevent: mapa\r\ndata: {"dsModulo":"Z9",\r\ndata: "x":1}\r\n\r\n' +
  'event: quadro\ndata: {"seq":1,"acesos":[]}\n\nretry: 3000\r' +
  'event: batimento\rdata: {}\r\r';

const ESPERADO = [
  ['mapa', '{"dsModulo":"Z9",\n"x":1}'],
  ['quadro', '{"seq":1,"acesos":[]}'],
  ['batimento', '{}'],
];

test('eventos com CRLF, LF e CR, data em várias linhas, comentário e retry', () => {
  const { eventos, retries } = ler([FLUXO]);
  assert.deepEqual(eventos, ESPERADO);
  assert.deepEqual(retries, [3000]);
});

test('o mesmo fluxo quebrado em pedaços de qualquer tamanho dá os mesmos eventos', () => {
  for (let tamanho = 1; tamanho <= FLUXO.length; tamanho++) {
    const pedacos = [];
    for (let i = 0; i < FLUXO.length; i += tamanho) pedacos.push(FLUXO.slice(i, i + tamanho));
    assert.deepEqual(ler(pedacos).eventos, ESPERADO, `pedaços de ${tamanho}`);
  }
  let semente = 7;
  const sorteio = () => (semente = (semente * 1103515245 + 12345) % 2 ** 31) / 2 ** 31;
  for (let rodada = 0; rodada < 300; rodada++) {
    const pedacos = [];
    for (let i = 0; i < FLUXO.length; ) {
      const n = 1 + Math.floor(sorteio() * 9);
      pedacos.push(FLUXO.slice(i, i + n));
      i += n;
    }
    assert.deepEqual(ler(pedacos).eventos, ESPERADO);
  }
});

test('tipo padrão, espaço só o primeiro, campo sem dois-pontos e campos desconhecidos', () => {
  const { eventos, retries } = ler(['data: um\ndata:dois\ndata\ndata:  tres\nid: 9\nfoo: x\nretry: 1x\n\n']);
  assert.deepEqual(eventos, [['message', 'um\ndois\n\n tres']]);
  assert.deepEqual(retries, []);
});

test('sem data não despacha; o tipo não passa para o evento seguinte', () => {
  const { eventos } = ler(['event: mapa\n\n', 'data: x\n\n']);
  assert.deepEqual(eventos, [['message', 'x']]);
});

test('evento maior que a capacidade é descartado', () => {
  const { eventos, leitor } = ler(['event: mapa\ndata: 0123456789abcdef\n\nevent: quadro\ndata: ok\n\n'], { capacidade: 10 });
  assert.deepEqual(eventos, [['quadro', 'ok']]);
  assert.equal(leitor.descartados, 1);
});
