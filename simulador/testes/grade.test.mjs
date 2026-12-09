import { test } from 'node:test';
import assert from 'node:assert/strict';
import { indiceDaLinha, lerMapa, lerQuadro, montarGrade } from '../lib/mapa.mjs';
import { gerarMapa, letra } from '../lib/mapa-falso.mjs';

test('a grade sai dos códigos, em qualquer ordem', () => {
  const g = montarGrade(['B2', 'A1', 'C3', 'A3', 'B1', 'X', '7']);
  assert.deepEqual(g.linhas, ['A', 'B', 'C']);
  assert.equal(g.colunas, 3);
  assert.equal(g.celula(0, 0), 'A1');
  assert.equal(g.celula(0, 1), null); // A2 não existe
  assert.equal(g.celula(2, 2), 'C3');
  assert.deepEqual(g.outros, ['X', '7']);
});

test('linhas depois do Z', () => {
  assert.equal(indiceDaLinha('A'), 0);
  assert.equal(indiceDaLinha('Z'), 25);
  assert.equal(indiceDaLinha('AA'), 26);
  assert.equal(letra(26), 'AA');
  const g = montarGrade(['AA1', 'B1', 'Z1']);
  assert.deepEqual(g.linhas, ['B', 'Z', 'AA']);
});

test('o mapa falso tem a fita do meio compartilhada, a trás com os índices da frente e a folga livre', () => {
  const m = gerarMapa({ linhas: 4, colunas: 6, ledsPorNicho: 9, folga: 3 });
  assert.deepEqual(m.saidas, [{ lado: 'F', leds: 285 }, { lado: 'T', leds: 285 }]);
  const n = Object.fromEntries(m.nichos.map((x) => [x.c, x]));
  assert.deepEqual(n.A1.F.c, [3, 11]);
  assert.deepEqual(n.A1.F.b, n.B1.F.c); // a fita do meio é dos dois
  assert.deepEqual(n.A6.F.b, [60, 68]); // a fita 1 volta da direita para a esquerda
  // Atrás começa no mesmo canto (como na API): mesmos índices; o espelho é só de quem olha.
  assert.deepEqual(n.A1.T, n.A1.F);
  assert.deepEqual(n.A6.T, n.A6.F);
  const usados = new Set();
  for (const x of m.nichos) {
    for (const lado of ['F', 'T']) {
      for (const [a, b] of [x[lado].c, x[lado].b]) {
        assert.ok(a >= 0 && b < 285 && b - a === 8);
        if (lado === 'F') for (let i = a; i <= b; i++) usados.add(i);
      }
    }
  }
  for (const i of [0, 1, 2]) assert.ok(!usados.has(i), `LED ${i} é da folga (o sinal)`);
  assert.equal(usados.size, 5 * 54);
});

test('lerMapa e lerQuadro ignoram o que o mapa não tem', () => {
  const mapa = lerMapa(JSON.stringify(gerarMapa({ lados: ['F'] })));
  assert.equal(mapa.saidas.length, 1);
  const q = lerQuadro(
    {
      seq: 3,
      acesos: [
        { n: 'a2', l: 'F', t: 'M', c: 'FFFFFF', r: 'F' },
        { n: 'A2', l: 'T', t: 'B', c: '00C853', r: 'F' },
        { n: 'Z9', l: 'F', t: 'B', c: 'FFFFFF', r: 'F' },
        { n: 'A3', l: 'F', t: 'B', c: 'nada', r: 'F' },
      ],
    },
    mapa,
  );
  assert.equal(q.seq, 3);
  assert.equal(q.acesos.length, 1);
  assert.equal(q.ignorados, 3);
  assert.deepEqual(q.acesos[0].rgb, [255, 255, 255]);
});
