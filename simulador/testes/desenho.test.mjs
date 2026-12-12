import { test } from 'node:test';
import assert from 'node:assert/strict';
import { MARE, SINAL, TESTE, desenhar, fitaCima, limitesEfetivos, marePosicao, ritmoAceso, testeDesenhar } from '../lib/desenho.mjs';
import { lerMapa, lerQuadro } from '../lib/mapa.mjs';
import { gerarMapa } from '../lib/mapa-falso.mjs';
import { espera, regraAtualizacao, versaoCodigo } from '../lib/conexao.mjs';

const mapa = lerMapa(gerarMapa());
const semTeto = { brilho: 255, correnteMa: 1e9, maPorCanal: 20 };
const leds = mapa.saidas.map((s) => s.leds);

function acesos(buf) {
  const r = [];
  for (let i = 0; i < buf.length / 3; i++) if (buf[i * 3] || buf[i * 3 + 1] || buf[i * 3 + 2]) r.push(i);
  return r;
}
const faixa = (a, b) => Array.from({ length: b - a + 1 }, (_, i) => a + i);

test('moldura acende cima e baixo; B só o de baixo; nada mais', () => {
  const q = lerQuadro({ seq: 1, acesos: [{ n: 'A1', l: 'F', t: 'M', c: 'FFFFFF', r: 'F' }, { n: 'B2', l: 'T', t: 'B', c: '00C853', r: 'F' }] }, mapa);
  const { saidas } = desenhar({ mapa, quadro: q, sinal: SINAL.APAGADO, agoraMs: 0, limites: semTeto, leds });
  const a1 = mapa.nichos.get('A1').lados.F;
  assert.deepEqual(acesos(saidas[0]), [...faixa(...a1.cima), ...faixa(...a1.baixo)].sort((x, y) => x - y));
  assert.deepEqual(acesos(saidas[1]), faixa(...mapa.nichos.get('B2').lados.T.baixo));
});

test('ritmos sincronizados pelo relógio', () => {
  const casos = [
    [0, true, true],
    [249, true, true],
    [250, false, true],
    [999, false, true],
    [1000, true, false],
    [1250, false, false],
    [2000, true, true],
  ];
  for (const [t, p, l] of casos) {
    assert.equal(ritmoAceso('P', t), p, `P em ${t}`);
    assert.equal(ritmoAceso('L', t), l, `L em ${t}`);
    assert.equal(ritmoAceso('F', t), true);
  }
});

test('teto de corrente escurece tudo na mesma proporção, e o brilho mantém o tom', () => {
  const q = lerQuadro({ seq: 1, acesos: [{ n: 'A1', l: 'F', t: 'M', c: 'FFFFFF', r: 'F' }] }, mapa);
  const cheio = desenhar({ mapa, quadro: q, agoraMs: 0, limites: semTeto, leds });
  assert.equal(cheio.correnteMa, 18 * 3 * 20);
  const meio = desenhar({ mapa, quadro: q, agoraMs: 0, limites: { ...semTeto, correnteMa: 540 }, leds });
  assert.ok(meio.correnteMa <= 540 && meio.correnteMa > 530);
  assert.equal(meio.saidas[0][3 * 3], 127);
  const ambar = lerQuadro({ seq: 1, acesos: [{ n: 'A1', l: 'F', t: 'B', c: 'FF8C00', r: 'F' }] }, mapa);
  const b = desenhar({ mapa, quadro: ambar, agoraMs: 0, limites: { ...semTeto, brilho: 160 }, leds });
  const i = mapa.nichos.get('A1').lados.F.baixo[0] * 3;
  assert.deepEqual([...b.saidas[0].slice(i, i + 3)], [160, Math.trunc((0x8c * 160) / 255), 0]);
  assert.deepEqual(limitesEfetivos({ brilho: 200, correnteMa: 5000, maPorCanal: -1 }), { brilho: 160, correnteMa: 5000, maPorCanal: 20 });
});

test('sinal nos 3 primeiros LEDs da saída 0, só sem nicho aceso', () => {
  const s = desenhar({ mapa: null, quadro: null, sinal: SINAL.CONECTANDO, agoraMs: 100, limites: semTeto, leds });
  assert.deepEqual(acesos(s.saidas[0]), [0, 1, 2]);
  assert.deepEqual([...s.saidas[0].slice(0, 3)], [255, 140, 0]);
  const apagado = desenhar({ mapa: null, quadro: null, sinal: SINAL.CONECTANDO, agoraMs: 1100, limites: semTeto, leds });
  assert.deepEqual(acesos(apagado.saidas[0]), []);
});

test('fita de cima: a primeira fita da saída 0, até o último trecho de cima que não é fita do meio', () => {
  assert.equal(fitaCima(mapa), 57); // 4 x 6: 3 de folga + 6 nichos de 9
  assert.equal(fitaCima(lerMapa(gerarMapa({ linhas: 3, colunas: 4, folga: 0, lados: ['F'] }))), 36); // a bancada
  const teste = lerMapa({
    dsModulo: 'Z9 / módulo 1',
    saidas: [{ lado: 'F', leds: 33 }, { lado: 'T', leds: 33 }],
    nichos: [
      { c: 'A1', F: { c: [3, 6], b: [21, 18] }, T: { c: [7, 10], b: [14, 17] } },
      { c: 'A2', F: { c: [7, 10], b: [14, 17] }, T: { c: [3, 6], b: [18, 21] } },
      { c: 'B1', F: { c: [18, 21], b: [25, 28] }, T: { c: [14, 17], b: [29, 32] } },
      { c: 'B2', F: { c: [14, 17], b: [29, 32] }, T: { c: [18, 21], b: [25, 28] } },
    ],
  });
  assert.equal(fitaCima(teste), 11); // o mesmo do teste do firmware
  assert.equal(fitaCima(null), 0);
});

test('maré: em fila na esquerda, em fila na direita na metade, a da direita sai primeiro, nunca se atravessam', () => {
  assert.deepEqual([0, 1, 2, 3].map((i) => marePosicao(i, 0, 36)), [0, 2000, 4000, 6000]);
  assert.deepEqual([0, 1, 2, 3].map((i) => marePosicao(i, MARE.cicloMs / 2, 36)), [29000, 31000, 33000, 35000]);
  const t = (MARE.cicloMs * 2) / 100;
  assert.equal(marePosicao(0, t, 36), 0);
  assert.equal(marePosicao(2, t, 36), 4000);
  assert.ok(marePosicao(3, t, 36) > 6000);
  for (let ms = 0; ms < MARE.cicloMs; ms += 5) {
    for (let i = 0; i < 3; i++) assert.ok(marePosicao(i, ms, 36) < marePosicao(i + 1, ms, 36), `${ms} ms, bolinha ${i}`);
    assert.equal(marePosicao(1, ms, 36), marePosicao(1, ms + MARE.cicloMs, 36));
  }
});

test('conectando: a maré na fita de cima; sem fita de cima que caiba, os 3 LEDs', () => {
  const s = desenhar({ mapa: null, quadro: null, sinal: SINAL.CONECTANDO, agoraMs: 0, limites: semTeto, leds: [36, 3], fitaCima: 36 });
  assert.deepEqual(acesos(s.saidas[0]), [0, 2, 4, 6]);
  assert.deepEqual([...s.saidas[0].slice(6, 9)], [255, 140, 0]);
  const meio = desenhar({ mapa: null, quadro: null, sinal: SINAL.CONECTANDO, agoraMs: MARE.cicloMs / 4, limites: semTeto, leds: [36, 3], fitaCima: 36 });
  const n = acesos(meio.saidas[0]).length;
  assert.ok(n >= 4 && n <= 8);
  const grande = desenhar({ mapa: null, quadro: null, sinal: SINAL.CONECTANDO, agoraMs: 0, limites: semTeto, leds: [36, 3], fitaCima: 500 });
  assert.deepEqual(acesos(grande.saidas[0]), [0, 2, 4, 6]);
  const curta = desenhar({ mapa: null, quadro: null, sinal: SINAL.CONECTANDO, agoraMs: 500, limites: semTeto, leds: [36, 3], fitaCima: 11 });
  assert.deepEqual(acesos(curta.saidas[0]), [0, 1, 2]);
  const conectou = desenhar({ mapa: null, quadro: null, sinal: SINAL.CONECTOU, agoraMs: 0, limites: semTeto, leds: [36, 3], fitaCima: 36 });
  assert.deepEqual(acesos(conectou.saidas[0]), faixa(0, 35));
  assert.deepEqual([...conectou.saidas[0].slice(0, 3)], [0, 255, 0]);
  const conectouApagado = desenhar({ mapa: null, quadro: null, sinal: SINAL.CONECTOU, agoraMs: 300, limites: semTeto, leds: [36, 3], fitaCima: 36 });
  assert.deepEqual(acesos(conectouApagado.saidas[0]), []);
  const conectouCurta = desenhar({ mapa: null, quadro: null, sinal: SINAL.CONECTOU, agoraMs: 0, limites: semTeto, leds: [36, 3], fitaCima: 11 });
  assert.deepEqual(acesos(conectouCurta.saidas[0]), [0, 1, 2]);
  const atualizando = desenhar({ mapa: null, quadro: null, sinal: SINAL.ATUALIZANDO, agoraMs: 0, limites: semTeto, leds: [36, 3], fitaCima: 36 });
  assert.deepEqual(acesos(atualizando.saidas[0]), [0, 1, 2]);
});

test('regras de versão, espera e atualização', () => {
  assert.equal(versaoCodigo('0.1.0'), 100);
  assert.equal(versaoCodigo('1.2.3'), 10203);
  assert.equal(versaoCodigo('x'), -1);
  assert.deepEqual([0, 1, 2, 3, 4, 5, 6].map((n) => espera(n, 0, 0)), [1000, 2000, 4000, 8000, 16000, 30000, 30000]);
  assert.equal(espera(0, 0, 0.999), 1199);
  assert.equal(espera(0, 250, 0), 250);
  assert.equal(regraAtualizacao(100, { atual: 102, minima: 101, url: '/x' }), 'ja');
  assert.equal(regraAtualizacao(101, { atual: 102, minima: 101, url: '/x' }), 'quando-vazio');
  assert.equal(regraAtualizacao(102, { atual: 102, minima: 101, url: '/x' }), 'nada');
  assert.equal(regraAtualizacao(100, null), 'nada');
});

test('teste das fitas: todos os LEDs nas três cores puras, com os tetos', () => {
  const em = (decorridoMs, limites = semTeto) => testeDesenhar({ decorridoMs, limites, leds: [33, 33] });
  for (const [ms, cor] of [[0, [255, 0, 0]], [TESTE.corMs - 1, [255, 0, 0]], [TESTE.corMs, [0, 255, 0]], [2 * TESTE.corMs, [0, 0, 255]], [3 * TESTE.corMs, [255, 0, 0]]]) {
    const { saidas, correnteMa } = em(ms);
    assert.equal(correnteMa, 66 * 20);
    for (const buf of saidas) for (let i = 0; i < 33; i++) assert.deepEqual([...buf.slice(i * 3, i * 3 + 3)], cor);
  }
  assert.equal(em(0, { ...semTeto, brilho: 60 }).saidas[0][0], 60);
  const fraca = em(0, { brilho: 60, correnteMa: 100, maPorCanal: 20 });
  assert.ok(fraca.correnteMa <= 100);
  assert.deepEqual([fraca.saidas[0][0], fraca.saidas[1][32 * 3]], [19, 19]);
});
