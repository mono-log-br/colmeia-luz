import { test } from 'node:test';
import assert from 'node:assert/strict';
import { DEMO, batidas, demoQuadro, posicaoDoCodigo, quique } from '../lib/demo.mjs';
import { lerMapa } from '../lib/mapa.mjs';
import { gerarMapa } from '../lib/mapa-falso.mjs';

// Os mesmos casos de firmware/testes/testes_demo.c.

test('código vira linha e coluna', () => {
  assert.deepEqual(posicaoDoCodigo('A1'), { linha: 0, coluna: 0 });
  assert.deepEqual(posicaoDoCodigo('B12'), { linha: 1, coluna: 11 });
  assert.deepEqual(posicaoDoCodigo('aa3'), { linha: 26, coluna: 2 });
  for (const ruim of ['1A', 'A', 'A0', 'A1x', null]) assert.equal(posicaoDoCodigo(ruim), null);
});

test('quica entre as pontas e conta as batidas', () => {
  assert.deepEqual([0, 1, 2, 3, 4, 5, 6, 7].map((n) => quique(n, 1, 4)), [1, 2, 3, 2, 1, 0, 1, 2]);
  assert.deepEqual([0, 1, 2, 3, 4, 5, 6].map((n) => quique(n, 0, 3)), [0, 1, 2, 1, 0, 1, 2]);
  assert.equal(quique(5, 0, 1), 0);
  assert.deepEqual([1, 2, 4, 5].map((n) => batidas(n, 1, 4)), [0, 1, 1, 2]);
  assert.deepEqual([3, 4].map((n) => batidas(n, 0, 3)), [1, 2]);
  assert.equal(batidas(9, 0, 1), 0);
});

test('a demo anda, troca de cor e festeja o canto', () => {
  const mapa = lerMapa(gerarMapa({ linhas: 3, colunas: 4, lados: ['F'] }));
  const em = (passo) => demoQuadro(mapa, passo * DEMO.passoMs).acesos;
  assert.deepEqual(em(0).map((a) => [a.nicho, a.rgb.join(','), a.moldura, a.ritmo]), [['A2', '255,0,0', true, 'F']]);
  assert.deepEqual(em(1).map((a) => [a.nicho, a.rgb.join(',')]), [['B3', '255,0,0']]);
  const canto = em(2);
  assert.equal(canto.length, 12);
  assert.ok(canto.every((a) => a.rgb.join(',') === '0,255,0'));
  assert.deepEqual(em(3).map((a) => [a.nicho, a.rgb.join(',')]), [['B3', '0,255,0']]);
  assert.deepEqual(em(4).map((a) => [a.nicho, a.rgb.join(',')]), [['A2', '0,255,255']]);
});

test('a demo acende o nicho nos dois lados', () => {
  const mapa = lerMapa(gerarMapa({ linhas: 2, colunas: 2 }));
  assert.deepEqual(demoQuadro(mapa, 0).acesos.map((a) => [a.nicho, a.saida]), [['A1', 0], ['A1', 1]]);
  assert.deepEqual(demoQuadro(null, 0).acesos, []);
});
