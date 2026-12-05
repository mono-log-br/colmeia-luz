import { test } from 'node:test';
import assert from 'node:assert/strict';
import { SINAL, desenhar, limitesEfetivos, ritmoAceso } from '../lib/desenho.mjs';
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
