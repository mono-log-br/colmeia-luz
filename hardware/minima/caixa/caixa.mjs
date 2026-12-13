// Caixa impressa em 3D da placa mínima de 4 canais: gera base.stl e tampa.stl (impressão FDM, PETG) e confere que nada
// encosta na placa. Uso: npm install && node caixa.mjs
//
// Medidas em mm, nas coordenadas do posicionar.py: x para a direita, y para a borda dos bornes, z = 0 na face de cima da
// placa. O y é invertido só ao criar os sólidos, para a peça não sair espelhada.
import { writeFileSync } from 'node:fs';
import Module from 'manifold-3d';

const m3d = await Module();
m3d.setup();
const { Manifold, setCircularSegments } = m3d;
setCircularSegments(48);

const L = 88, A = 52, PLACA = 1.6;                       // a placa
const FOLGA = 0.8, PAREDE = 2.2, FUNDO = 2, SOB = 3.2;   // SOB: vão para as pontas de solda
const TETO = 14.8, TAMPA = 2.2;                          // TETO: 0,6 acima da tela
const DIVISA = 3, ENCAIXE = 1.5;                         // onde a tampa encontra a base
const FUROS = [[4, 26.1], [50, 4], [84, 4], [84, 24]];   // iguais aos do posicionar.py
const X = (k) => 14.79 + 17.78 * k;                      // começo do canal k
const LEDS = [0, 1, 2, 3].map((k) => [X(k) + 2.8, 32.6]);
// bornes WAGO 2601, pela folha de dados: [x, vias, nome]; 14,5 mm de corpo, 12,75 de altura, 20,9 com a alavanca aberta
const BORNES = [[4.21, 2, ''], ...['F1', 'F2', 'T1', 'T2'].map((nome, k) => [X(k) + 2.89, 3, nome])];
const LARGURA = (vias) => 3.5 * (vias - 1) + 5;
const Y_BORNE = 38.05, Y_JANELA = 41;                    // fundo do borne; onde a tampa abre para a alavanca girar
const TELA = [2.2, 2.8, 36.4, 21.4];                     // janela, com 1 mm de aba sobre a moldura da tela

const Z0 = -PLACA - SOB, ZF = Z0 - FUNDO, ZT = TETO + TAMPA;
const X0 = -FOLGA, X1 = L + FOLGA, Y0 = -FOLGA, Y1 = A + 0.3;
const bloco = (x0, y0, z0, x1, y1, z1) => Manifold.cube([x1 - x0, y1 - y0, z1 - z0]).translate([x0, -y1, z0]);
const cilindro = (x, y, z0, z1, d, d2 = d) => Manifold.cylinder(z1 - z0, d / 2, d2 / 2).translate([x, -y, z0]);
const soma = (...p) => Manifold.union(p.flat());
// bloco com os quatro cantos verticais arredondados
const casca = (z0, z1, p, r = 3) => Manifold.hull([X0 - p + r, X1 + p - r].flatMap((x) =>
  [Y0 - p + r, Y1 + p - r].map((y) => cilindro(x, y, z0, z1, 2 * r))));
const vao = (z0, z1) => bloco(X0, Y0, z0, X1, Y1, z1);

// ---------------------------------------------------------------- base
let base = casca(ZF, DIVISA, PAREDE).subtract(vao(Z0, 50));
base = base.subtract(casca(DIVISA - ENCAIXE, 50, PAREDE / 2 + 0.1, 2));           // degrau: fica só a metade de fora
const orelhas = [[X0 - PAREDE - 6, 40], [X1 + PAREDE + 6, 40]];
for (const [x, y] of orelhas) {
  const dentro = x < 0 ? X0 - 1 : X1 + 1;
  base = base.add(Manifold.hull([cilindro(x, y, ZF, ZF + 3.5, 11), cilindro(dentro, y - 7, ZF, ZF + 3.5, 2),
    cilindro(dentro, y + 7, ZF, ZF + 3.5, 2)]).subtract(vao(Z0, 50)));
}
base = base.add(soma(FUROS.map(([x, y]) => cilindro(x, y, Z0 - 0.5, -PLACA, 7))));
base = base.add(bloco(6, 49.8, Z0 - 0.5, 82, 51.2, -PLACA));                             // apoio embaixo dos bornes
base = base.subtract(soma(FUROS.map(([x, y]) => soma(cilindro(x, y, ZF - 1, 10, 3.4),
  cilindro(x, y, ZF - 1, ZF + 1.8, 6.4)))));                                       // parafuso M3 por baixo
base = base.subtract(soma(orelhas.map(([x, y]) => cilindro(x, y, ZF - 1, 10, 4.5))));
const janelas = (z) => soma(BORNES.map(([x, vias]) => bloco(x - 0.35, Y_JANELA, z, x + LARGURA(vias) + 0.35, 70, 50)));
base = base.subtract(janelas(0));                                                        // frente dos bornes

// ---------------------------------------------------------------- tampa
let tampa = casca(DIVISA, ZT, PAREDE).add(casca(DIVISA - ENCAIXE + 0.2, DIVISA + 0.1, PAREDE / 2 - 0.1, 2));
tampa = tampa.subtract(vao(-50, TETO));
tampa = tampa.add(soma(FUROS.map(([x, y]) => cilindro(x, y, 0.1, TETO + 0.5, 6.4))));
tampa = tampa.subtract(soma(FUROS.map(([x, y]) => cilindro(x, y, -1, 11, 2.6))));        // o M3 abre a rosca no plástico
tampa = tampa.subtract(janelas(-50));                                                    // alavancas à mostra
tampa = tampa.subtract(Manifold.hull([bloco(TELA[0], TELA[1], TETO - 1, TELA[2], TELA[3], TETO + 0.1),
  bloco(TELA[0] - 1.6, TELA[1] - 1.6, ZT, TELA[2] + 1.6, TELA[3] + 1.6, ZT + 0.1)]));    // janela chanfrada
tampa = tampa.subtract(bloco(-20, 5.4, 5, X0 + 0.1, 18.8, 13.6));                        // tomada USB-C
tampa = tampa.subtract(bloco(6, -20, 7.6, 10.4, Y0 + 0.1, 11.4));                        // botão BOOT, com um clipe
tampa = tampa.subtract(soma(LEDS.map(([x, y]) => cilindro(x, y, TETO - 1, ZT + 1, 3.2))));

// letras gravadas na tampa: traços numa grade de 2 x 4
const TRACOS = { F: [[0, 0, 0, 4], [0, 0, 2, 0], [0, 2, 1.6, 2]], T: [[0, 0, 2, 0], [1, 0, 1, 4]], 1: [[1, 0, 1, 4], [0.2, 0.8, 1, 0]],
  2: [[0, 0, 2, 0], [2, 0, 2, 2], [2, 2, 0, 2], [0, 2, 0, 4], [0, 4, 2, 4]],
  D: [[0, 0, 0, 4], [0, 0, 1.3, 0], [1.3, 0, 2, 0.8], [2, 0.8, 2, 3.2], [2, 3.2, 1.3, 4], [1.3, 4, 0, 4]],
  '+': [[0, 2, 2, 2], [1, 1, 1, 3]], '-': [[0, 2, 2, 2]] };
const letra = (s, x, y, escala, traco) => TRACOS[s].map(([a, b, c, d]) => Manifold.hull([[a, b], [c, d]].map(([u, v]) =>
  cilindro(x + (u - 1) * escala, y + (v - 2) * escala, ZT - 0.6, ZT + 1, traco))));
tampa = tampa.subtract(soma(BORNES.flatMap(([x, vias, nome]) => [
  ...[...(vias === 3 ? '+D-' : '+-')].map((s, k) => letra(s, x + 2.44 + 3.5 * k, 39, 0.5, 0.6)),
  ...[...nome].map((s, k) => letra(s, x + 4.6 + 3.1 * k, 35.6, 0.85, 0.8))]).flat()));

// ---------------------------------------------------------------- conferência: volumes das peças contra a caixa
const pecas = {
  placa: bloco(0, 0, -PLACA, L, A, 0).subtract(soma(FUROS.map(([x, y]) => cilindro(x, y, -5, 5, 3.2)))),
  controladora: bloco(1.2, 1.94, 7.8, 37.56, 22.26, 14.2),
  soquetes: soma(bloco(11.2, 1.95, 0, 34.1, 4.45, 11), bloco(11.2, 19.7, 0, 34.1, 22.3, 11)),
  bornes: soma(BORNES.map(([x, vias]) => bloco(x, Y_BORNE, 0, x + LARGURA(vias), 52.55, 12.75))),
  alavancas: soma(BORNES.map(([x, vias]) => bloco(x, 42, 10.4, x + LARGURA(vias), 54.65, 20.9))),   // todo o giro
  capacitor: cilindro(59.75, 9, 0, 12.5, 8.2),
  Q1: bloco(8.2, 26.4, 0, 15.2, 37.5, 2.4),
  solda: soma(BORNES.flatMap(([x, vias]) => [...Array(vias).keys()].flatMap((v) => [42.2, 47.2].map((y) =>
    cilindro(x + 2.44 + 3.5 * v, y, -PLACA - 2.8, -PLACA, 2.4))))),
};
let erros = 0;
for (const [nome, solido] of Object.entries(pecas)) {
  for (const [parte, corpo] of [['base', base], ['tampa', tampa]]) {
    const comum = corpo.intersect(solido).volume();
    if (comum > 0.01) { erros++; console.log(`  ${nome} bate na ${parte}: ${comum.toFixed(2)} mm3`); }
  }
}
const encontro = base.intersect(tampa).volume();
if (encontro > 0.01) { erros++; console.log(`  a tampa bate na base: ${encontro.toFixed(2)} mm3`); }

// ---------------------------------------------------------------- STL
function stl(solido, arquivo) {
  const m = solido.getMesh(), n = m.triVerts.length / 3, b = Buffer.alloc(84 + 50 * n);
  b.writeUInt32LE(n, 80);
  for (let t = 0; t < n; t++) {
    for (let k = 0; k < 3; k++) {
      const v = m.triVerts[3 * t + k] * m.numProp;
      for (let e = 0; e < 3; e++) b.writeFloatLE(m.vertProperties[v + e], 84 + 50 * t + 12 + 12 * k + 4 * e);
    }
  }
  writeFileSync(arquivo, b);
}
const PETG = 1.27e-3;
for (const [nome, s] of [['base', base], ['tampa', tampa]]) {
  console.log(`${nome}: ${s.decompose().length} corpo(s), ${(s.volume() / 1000).toFixed(1)} cm3, até ${(s.volume() * PETG).toFixed(0)} g`);
}
stl(base, 'base.stl');
stl(tampa.rotate([180, 0, 0]), 'tampa.stl');                                            // o lado de cima na mesa
const c = base.add(tampa).boundingBox();
console.log('fora:', c.max.map((v, i) => (v - c.min[i]).toFixed(1)).join(' x '), 'mm (com as orelhas)');
if (erros) process.exit(1);
console.log('ok: nada encosta na placa');
