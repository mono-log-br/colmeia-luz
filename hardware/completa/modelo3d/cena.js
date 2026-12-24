import * as T from 'three';
import { OrbitControls } from 'three/examples/jsm/controls/OrbitControls.js';
import logoSvg from './logo.svg';
import { RoomEnvironment } from 'three/examples/jsm/environments/RoomEnvironment.js';

// Medidas em mm. JLCMC BR10352: 121,5 x 28,8, 100 de comprimento. Placa: 115,7 x 98, deitada nas ranhuras.
const L = 121.5, A = 28.8, C = 100, PX = 115.7, PZ = 98, H = PX / 2, YT = -7.3;   // YT: face de cima da placa
const renderizador = new T.WebGLRenderer({ antialias: true, preserveDrawingBuffer: true });
renderizador.setPixelRatio(Math.min(devicePixelRatio, 2));
renderizador.shadowMap.enabled = true;
renderizador.shadowMap.type = T.PCFSoftShadowMap;
renderizador.toneMapping = T.ACESFilmicToneMapping;
renderizador.toneMappingExposure = 0.95;
document.getElementById('cena').appendChild(renderizador.domElement);
const cena = new T.Scene();
cena.background = new T.Color('#dfe2e6');
cena.environment = new T.PMREMGenerator(renderizador).fromScene(new RoomEnvironment(), 0.04).texture;
cena.environmentIntensity = 0.5; cena.environmentRotation.set(0.5, 0.6, 0);
const camera = new T.PerspectiveCamera(32, 1, 10, 4000);
const controle = new OrbitControls(camera, renderizador.domElement);
controle.enableDamping = true;
const sol = new T.DirectionalLight('#ffffff', 1.9);
sol.position.set(-180, 260, 380); sol.castShadow = true;
sol.shadow.mapSize.set(2048, 2048); sol.shadow.radius = 6; sol.shadow.bias = -0.0006;
Object.assign(sol.shadow.camera, { left: -260, right: 260, top: 260, bottom: -260, far: 1200 });
cena.add(sol);
const luz2 = new T.DirectionalLight('#ffffff', 0.45); luz2.position.set(-200, 160, -400); cena.add(luz2);

const mat = (cor, metal = 0, rug = 0.6, extra = {}) =>
  new T.MeshStandardMaterial({ color: cor, metalness: metal, roughness: rug, ...extra });
const M = {
  anod: mat('#1b1c1f', 0.65, 0.42), painel: mat('#0d0e10', 0, 0.6), laranjaB: mat('#e8791a', 0, 0.5), verdeB: mat('#5fae5f', 0, 0.5),
  alu: mat('#aeb3b8', 0.75, 0.48), aluTampa: mat('#b6bbc0', 0.75, 0.45), aco: mat('#b4b8bc', 0.8, 0.4),
  latao: mat('#c9a24b', 1, 0.3), preto: mat('#17181a', 0, 0.8), borracha: mat('#202124', 0, 0.9),
  placa: mat('#0f4a27', 0, 0.85), cobreado: mat('#d9d9d4', 0.9, 0.35), branco: mat('#dcd9cf', 0, 0.8),
  verde: mat('#2f8f4e', 0, 0.5), rosa: mat('#e58aa8', 0, 0.35, { transparent: true, opacity: 0.85 }),
  azul: mat('#27408b', 0, 0.5), vermelho: mat('#b3261e', 0, 0.6), amarelo: mat('#f2c230', 0, 0.6),
  laranja: mat('#c8741a', 0, 0.45), cinza: mat('#8d9297', 0.3, 0.5), modulo: mat('#a9adb2', 0.6, 0.6),
  vidro: new T.MeshPhysicalMaterial({ color: '#ffffff', transparent: true, opacity: 0.16, roughness: 0.05, metalness: 0 }),
};
function por(grupo, geo, material, x, y, z) {
  const m = new T.Mesh(geo, material);
  m.position.set(x, y, z); m.castShadow = m.receiveShadow = true; grupo.add(m); return m;
}
function arredondado(l, a, r) {
  const s = new T.Shape(), x = -l / 2, y = -a / 2;
  s.moveTo(x + r, y); s.lineTo(x + l - r, y); s.absarc(x + l - r, y + r, r, -Math.PI / 2, 0);
  s.lineTo(x + l, y + a - r); s.absarc(x + l - r, y + a - r, r, 0, Math.PI / 2);
  s.lineTo(x + r, y + a); s.absarc(x + r, y + a - r, r, Math.PI / 2, Math.PI);
  s.lineTo(x, y + r); s.absarc(x + r, y + r, r, Math.PI, Math.PI * 1.5); return s;
}
const extrudar = (s, h, b = 0) => new T.ExtrudeGeometry(s, b
  ? { depth: h - 2 * b, bevelEnabled: true, bevelSize: b, bevelThickness: b, bevelOffset: -b, bevelSegments: 4, curveSegments: 24 }
  : { depth: h, bevelEnabled: false, curveSegments: 24 });
const cilindro = (grupo, material, r, h, x, y, z, eixo = 'z', r2 = r, lados = 40) => {
  const m = por(grupo, new T.CylinderGeometry(r2, r, h, lados), material, x, y, z);
  if (eixo === 'z') m.rotation.x = Math.PI / 2; if (eixo === 'x') m.rotation.z = Math.PI / 2; return m;
};

function textura(l, a, desenhar) {
  const c = document.createElement('canvas'); c.width = l; c.height = a; desenhar(c.getContext('2d'), l, a);
  const t = new T.CanvasTexture(c); t.colorSpace = T.SRGBColorSpace; t.anisotropy = 8; return t;
}

const corpo = new T.Group(), frente = new T.Group(), tras = new T.Group(), placa = new T.Group(), plugues = new T.Group(), soltos = new T.Group();
cena.add(corpo, frente, tras, placa, plugues, soltos);
function cabo(grupo, pts, r, material) {
  const c = new T.CatmullRomCurve3(pts.map((p) => new T.Vector3(...p)));
  return por(grupo, new T.TubeGeometry(c, 60, r, 12), material, 0, 0, 0);
}
const caixote = (g, m, x0, y0, z0, x1, y1, z1) => por(g, new T.BoxGeometry(x1 - x0, y1 - y0, z1 - z0), m, (x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2);

// ------------------------------------------------ perfil extrudado em peça única, com as ranhuras do desenho
const p0 = arredondado(L, A, 2.6); p0.holes.push(arredondado(116.3, 24.4, .8));
por(corpo, extrudar(p0, C), M.anod, 0, 0, -C / 2);
for (const s of [-1, 1]) {
  for (const y of [-12.2 + 5.3, -12.2 + 8.7, 12.2 - 6.5, 12.2 - 9.9]) caixote(corpo, M.anod, s * 57.6 - .6, y, -C / 2, s * 57.6 + .6, y + 1.2, C / 2);
  caixote(corpo, M.anod, s * 57.6 - .6, -12.2, -C / 2, s * 57.6 + .6, -8.9, C / 2);
  for (let k = 0; k < 11; k++) caixote(corpo, M.painel, s * L / 2 - .25, -10.4 + k * 2, -C / 2, s * L / 2 + .05, -9.6 + k * 2, C / 2);
}

// ------------------------------------------------ painéis das pontas: placas de circuito pretas, com a serigrafia
const PXMM = 16;
function painel(grupo, z, sentido, desenho) {
  por(grupo, extrudar(arredondado(L, A, 2.6), 1.5), M.painel, 0, 0, z);
  const t = textura(L * PXMM, A * PXMM, (g) => {
    g.fillStyle = g.strokeStyle = '#f2f2f0'; g.lineJoin = 'round';
    const X = (x) => (x + L / 2) * PXMM, Y = (y) => (A / 2 - y) * PXMM;
    const txt = (s, x, y, mm, o = {}) => {
      g.save(); g.translate(X(x), Y(y)); if (o.r) g.rotate(o.r); g.font = `${o.p || 600} ${mm * PXMM}px Bahnschrift, Segoe UI, sans-serif`; g.textAlign = o.a || 'center'; g.textBaseline = 'middle';
      if (o.tarja) { const w = g.measureText(s).width + mm * PXMM * .9, h = mm * PXMM * 1.35; g.beginPath(); g.roundRect(-w / 2, -h / 2, w, h, h * .3); g.fill(); g.fillStyle = '#0d0e10'; }
      g.fillText(s, 0, mm * PXMM * .06); g.restore();
    };
    const caixaT = (x0, y0, x1, y1, r = 1.5, w = .35) => { g.lineWidth = w * PXMM; g.beginPath(); g.roundRect(X(x0), Y(y1), (x1 - x0) * PXMM, (y1 - y0) * PXMM, r * PXMM); g.stroke(); };
    desenho(txt, caixaT, g);
  });
  const m = por(grupo, new T.PlaneGeometry(L, A), new T.MeshStandardMaterial({ map: t, transparent: true, roughness: .6 }), 0, 0, sentido > 0 ? z + 1.64 : z - 0.04);
  m.castShadow = false; if (sentido < 0) m.rotation.y = Math.PI;
  for (const sx of [-1, 1]) for (const sy of [-1, 1]) {
    const zc = sentido > 0 ? z + 1.6 : z;
    cilindro(grupo, M.painel, 2.25, 1.2, sx * 57.05, sy * 10.8, zc + sentido * .6);
    cilindro(grupo, M.aco, 1.2, .2, sx * 57.05, sy * 10.8, zc + sentido * 1.2, 'z', 1.2, 6);
  }
}


const ZF = C / 2, zf = ZF + 1.6, zt = -ZF - 1.6, XS = -52.5, YS = 1.5, XR = -36;
const VIA = (bloco, k) => [-21.05, -8.3, 24.72][bloco] + k * 5.08;   // Kefa KF142R: blocos de 2, 6 e 6 vias
const FITAS = [['Frente 1', 1, 0, -6.7], ['Frente 2', 1, 3, 10.7], ['Trás 1', 2, 0, 28.1], ['Trás 2', 2, 3, 45.5]];   // nome, bloco, 1ª via, centro do fusível
const TX = 33.5, TY = 0, XU = 5, XM = -7, XG = -17, XL = [-28, -34.5, -41, -47.5];
painel(frente, ZF, 1, (txt) => {
  txt('Antena', XS + 2.6, 10.6, 2, { tarja: 1 }); txt('Ethernet', XR, -10.4, 2, { tarja: 1 });
  txt('5 V', (VIA(0, 0) + VIA(0, 1)) / 2, 10.6, 2.2, { tarja: 1 }); ['+', '−'].forEach((s, i) => txt(s, VIA(0, i), -11.3, 2.2));
  for (const [nome, b, v, xf] of FITAS) {
    txt(nome, xf, 12.45, 1.9); ['+5V', 'DADO', 'GND'].forEach((s, i) => txt(s, VIA(b, v + i), -11.3, 1.5));
  }
});
const caminhos = [...logoSvg.matchAll(/<path fill="([^"]+)"(?: fill-opacity="([^"]+)")? d="([^"]+)"/g)];
painel(tras, zt, -1, (txt, caixaT, g) => {
  caixaT(-TX - 20, TY - 11.6, -TX + 20, TY + 11.6, 2);
  g.save(); g.translate((-10 + L / 2) * PXMM, (A / 2 - 12) * PXMM); g.scale(PXMM * .3, PXMM * .3);
  for (const [, cor, op, d] of caminhos) { g.fillStyle = cor; g.globalAlpha = +(op || 1); g.fill(new Path2D(d)); }
  g.restore(); g.fillStyle = '#f2f2f0';
  
  txt('USB-C', -XU, -10.9, 1.5, { tarja: 1 }); txt('MODO', -XM, -10.9, 1.5, { tarja: 1 }); txt('CONFIG', -XG, -10.9, 1.5, { tarja: 1 });
  ['F1', 'F2', 'T1', 'T2'].forEach((s, i) => txt(s, -XL[i], -10.6, 1.9)); txt('Saídas', -(XL[1] + XL[2]) / 2, -.6, 1.8);
});
const tTela = textura(640, 344, (g, l, a) => {
  g.fillStyle = '#05090f'; g.fillRect(0, 0, l, a); g.fillStyle = '#37d67a'; g.beginPath(); g.arc(70, 82, 22, 0, 7); g.fill();
  g.fillStyle = '#fff'; g.font = '600 64px Segoe UI, sans-serif'; g.fillText('Conectada', 120, 104);
  g.fillStyle = '#9fb3c8'; g.font = '44px Segoe UI, sans-serif'; g.fillText('Módulo 1', 48, 200); g.fillText('Wi-Fi  ▂▄▆█', 48, 284);
});



caixote(tras, M.preto, TX - 18.6, TY - 10.8, zt - 0.15, TX + 18.6, TY + 10.8, zt + 1);
const mt = por(tras, new T.PlaneGeometry(32.35, 17.39), new T.MeshBasicMaterial({ map: tTela, toneMapped: false }), TX, TY, zt - 0.25); mt.rotation.y = Math.PI; mt.castShadow = false;
const vd = por(tras, new T.PlaneGeometry(37, 21.4), M.vidro, TX, TY, zt - 0.6); vd.rotation.y = Math.PI; vd.castShadow = false;
caixote(tras, M.azul, TX - 19.25, TY - 11, zt + 4, TX + 19.25, TY + 11, zt + 5.6); caixote(tras, M.branco, TX - 9, TY - 8, zt + 5.6, TX + 9, TY - 2, zt + 11);
// antena: SMA no painel e haste articulada
const ant = new T.Group(); ant.position.x = XS; frente.add(ant);
cilindro(ant, M.latao, 4.4, 2, 0, YS, zf + 1, 'z', 4.4, 6); cilindro(ant, M.latao, 3.1, 12, 0, YS, zf + 3);
cilindro(ant, M.latao, 2.6, 8, 0, YS, ZF - 4);
cilindro(ant, M.preto, 4.8, 11, 0, YS, zf + 11, 'z', 4.4, 18); cilindro(ant, M.preto, 4.2, 8, 0, YS, zf + 20);
cilindro(ant, M.preto, 4.4, 11, 0, YS, zf + 25, 'x');
cilindro(ant, M.preto, 4.6, 74, 0, YS + 39, zf + 25, 'y', 5.2); cilindro(ant, M.preto, 5.2, 6, 0, YS + 79, zf + 25, 'y', 4.4);

const ZP0 = -PZ / 2, YB = YT;
const pc = (m, x0, z0, x1, z1, h0, h1, g = placa) => caixote(g, m, x0 - H, YB + h0, ZP0 + z0, x1 - H, YB + h1, ZP0 + z1);
const pcil = (m, r, x, z, h0, h1) => cilindro(placa, m, r, h1 - h0, x - H, YB + (h0 + h1) / 2, ZP0 + z, 'y');
const rx = TX + H;
pc(M.placa, 0, 16, PX, PZ, -1.6, 0); pc(M.placa, 0, 0, rx - 20, 16, -1.6, 0); pc(M.placa, rx + 20, 0, PX, 16, -1.6, 0);   // recorte para a tela
const ts = textura(PX * 14, PZ * 14, (g) => {
  g.fillStyle = '#fff'; const t = (s, x, z, mm) => { g.font = `600 ${mm * 14}px Bahnschrift, Segoe UI, sans-serif`; g.textAlign = 'center'; g.fillText(s, x * 14, z * 14); };
  t('colmeia-luz v1', 88, 46, 3); t('TELA', rx, 32, 1.8); t('ETHERNET', XR + H, 68, 1.8);
});
const pl = por(placa, new T.PlaneGeometry(PX, PZ), new T.MeshBasicMaterial({ map: ts, transparent: true }), 0, YB + 0.06, 0); pl.rotation.x = -Math.PI / 2; pl.castShadow = false;
for (const x of [43, 53]) { pc(M.preto, x - 3.3, 71, x + 3.3, 77.2, 0, 2.3); pc(M.aco, x - 2.8, 77.2, x + 2.8, 80, 0, 1.2); }
for (const x of [62, 76, 90, 104]) { pcil(M.azul, 4, x, 72, 0, 12); pcil(M.aco, 3.7, x, 72, 12, 12.1); pc(M.preto, x - 2, 61, x + 1, 62.7, 0, 1.2); pc(M.preto, x - 1.5, 57, x - .2, 59, 0, .6); }
pc(M.placa, 3, 50, 16.2, 62.5, 0, 0.8); pc(M.modulo, 3.4, 50.4, 15.8, 60.9, 0.8, 2.4); pcil(M.latao, 0.8, 13, 61.8, 0.8, 1.9);
pc(M.preto, 55, 30, 61.5, 33.5, 0, 1.7); for (const z of [38, 43, 48]) pc(M.preto, 55, z, 59.5, z + 2.7, 0, 2.2);
pc(M.branco, rx - 9, 20, rx + 9, 25, 0, 6); for (const x of [27, 35]) { pc(M.aco, x, 26, x + 5, 31, 0, 1.6); pcil(M.preto, 1.2, x + 2.5, 28.5, 1.6, 2); }
for (let i = 0; i < 14; i++) pc(i % 3 ? M.preto : M.branco, 25 + (i % 7) * 3, 38 + Math.floor(i / 7) * 4, 26.3 + (i % 7) * 3, 40 + Math.floor(i / 7) * 4, 0, 0.6);
cabo(frente, [[13 - H, YB + 2.4, ZP0 + 61.8], [12 - H, YB + 6, ZP0 + 68], [6 - H, 3, ZP0 + 80], [XS, YS, ZF - 7]], .6, M.preto).castShadow = false;
pc(M.aco, XU + H - 4.5, -1.4, XU + H + 4.5, 6, 0.2, 3.5); for (const x of [XM, XG]) { pc(M.cinza, x + H - 3, 2, x + H + 3, 6, 0, 4); cilindro(placa, M.azul, 1.7, 5, x, YB + 2.2, ZP0 - 0.5); cilindro(tras, M.azul, 1.7, 1.4, x, YB + 2.2, zt - .4); }
const fusivel = mat('#d9a05b', 0, .35, { transparent: true, opacity: .93 }), tf5 = textura(220, 80, (g) => { g.fillStyle = '#fff'; g.font = '700 64px Segoe UI, sans-serif'; g.textAlign = 'center'; g.fillText('5', 110, 62); });
// fusíveis: placa em pé atrás da tampa, um por saída, acima dos bornes
pc(M.placa, 42, 83.4, 112.5, 85, .2, 19.3); pc(M.preto, 46, 80.8, 76.5, 83.3, 0, 2.5);
for (let i = 0; i < 12; i++) pc(M.latao, 46.9 + i * 2.54, 81.7, 47.5 + i * 2.54, 85.6, 1, 1.6);
for (const [, , , xf] of FITAS) {
  const x = xf + H;
  pc(M.preto, x - 8.6, 85, x + 8.6, 96.5, 11.7, 19.3); pc(M.preto, x - 8.6, 96.5, x - 7, 98, 11.7, 19.3); pc(M.preto, x + 7, 96.5, x + 8.6, 98, 11.7, 19.3);
  pc(mat('#000', 0, 1), x - 6.1, 100.66, x + 6.1, 100.7, 13, 18, frente);
  pc(fusivel, x - 5.45, 95, x + 5.45, 104, 13.6, 17.4);
  const m5 = por(placa, new T.PlaneGeometry(10, 3.6), new T.MeshBasicMaterial({ map: tf5, transparent: true }), xf, YB + 15.5, ZP0 + 104.05); m5.castShadow = false;
}
const luz = mat('#37d67a', 0, .3, { emissive: '#37d67a', emissiveIntensity: 1.2 });
for (const x of XL) { cilindro(placa, luz, 1.5, 5, x, YB + 2.2, ZP0 - 0.6); cilindro(tras, luz, 1.5, 1, x, YB + 2.2, zt - .3); }
const cr = XR + H;
pc(M.azul, cr - 11.5, 72, cr + 11.5, 97, 3, 4.6); pc(M.modulo, cr - 8, 75, cr + 8, 99.7, 4.6, 18);
for (const x of [cr - 10.9, cr + 9.4]) pc(M.preto, x, 76, x + 1.5, 91.5, 0, 3);
const preto0 = mat('#000', 0, 1), zo = PZ + 2.52;
pc(preto0, cr - 8.3, zo, cr + 8.3, zo + .05, 4.3, 18.3, frente); pc(M.modulo, cr - 7.8, zo + .05, cr + 7.8, zo + .1, 4.8, 17.8, frente);
pc(preto0, cr - 6, zo + .1, cr + 6, zo + .15, 6.4, 13.8, frente); pc(preto0, cr - 3, zo + .1, cr + 3, zo + .15, 13.8, 16, frente);
pc(mat('#000', 0, 1), XU + H - 4.8, -3.25, XU + H + 4.8, -3.15, -0.1, 3.9, tras); pc(M.aco, XU + H - 4, -3.35, XU + H + 4, -3.25, 0.6, 3.2, tras); pc(mat('#000', 0, 1), XU + H - 3.5, -3.4, XU + H + 3.5, -3.35, 1.1, 2.7, tras);
// bornes de mola com tecla (Kefa KF142R-5,08: 14,2 de fundo, 13,7 de altura): as teclas ficam fora da caixa
const ZFACE = 61, FIO = 7.4;
caixote(placa, M.placa, -24.2, YB - 1.6, 48, 54.4, YB, 58.8);
[2, 6, 6].forEach((n, b) => {
  const x0 = VIA(b, 0) - 3.2, x1 = VIA(b, n - 1) + 4.3, z = ZFACE;
  caixote(placa, M.verdeB, x0, YB, z - 13.8, x1, YB + 10.4, z);
  for (let i = 0; i < n; i++) {
    const xv = VIA(b, i);
    caixote(placa, M.laranjaB, xv - 2.4, YB + 12.5, z - 5.5, xv + 2.4, YB + 13.7, z + .4); caixote(placa, M.laranjaB, xv - .7, YB + 10.4, z - 7, xv + .7, YB + 12.6, z - 2);
    caixote(placa, M.laranjaB, xv - 2.4, YB + 11, z - .5, xv + 2.4, YB + 13.7, z + .4); cilindro(placa, mat('#0a0a0a', 0, 1), 1.5, .1, xv, YB + FIO, z + .03);
  }
});
function fios(xs, cores, raio, destino) {
  const q = new T.Group(); plugues.add(q); xs.forEach((xv, i) => cabo(q, destino(xv, i, YB + FIO, ZFACE - 1), raio, cores[i]));
}
const cf = [M.vermelho, M.verde, M.preto], yb = -A / 2;
for (const [, b, v] of FITAS) fios([0, 1, 2].map((i) => VIA(b, v + i)), cf, 1.05, (xv, i, y, z) => [[xv, y, z], [xv, y, z + 10], [xv * .7 + VIA(b, v + 1) * .3, y - 5, z + 28], [VIA(b, v + 1) + (i - 1) * 2.2, yb + 1.5, z + 70]]);
// fonte externa LPV-60-5, com os dois fios direto no borne
const fonte = new T.Group(); cena.add(fonte);
const FX = -185, zh = 88;
fios([VIA(0, 0), VIA(0, 1)], [M.vermelho, M.preto], 1.5, (xv, i, y, z) => [[xv, y, z], [xv, y, z + 12 + i * 3], [xv - 14, yb + 3, z + 30 + i * 4], [-90, yb + 1.6, zh + 18 + i * 4], [FX + 22, yb + 2, zh + 22 + i * 4], [FX + 2 + i * 7, yb + 12, 78]]);
caixote(fonte, mat('#3a3d42', 0, .7), FX - 17.25, yb, -82, FX + 25.25, yb + 32, 80.5);
const tf = textura(420, 1400, (g, l, a) => { g.fillStyle = '#eceae2'; g.fillRect(0, 0, l, a); g.save(); g.translate(l / 2, a / 2); g.rotate(-Math.PI / 2); g.fillStyle = '#1a1a1a'; g.textAlign = 'center'; g.font = '700 120px Segoe UI, sans-serif'; g.fillText('LPV-60-5', 0, -20); g.font = '62px Segoe UI, sans-serif'; g.fillText('90-264 V~   5 V  8 A   IP67', 0, 90); g.restore(); });
const ef = por(fonte, new T.PlaneGeometry(36, 120), new T.MeshStandardMaterial({ map: tf, roughness: .8 }), FX + 4, yb + 32.1, 0); ef.rotation.x = -Math.PI / 2; ef.castShadow = false;
for (const [k, m] of [[0, M.azul], [6, mat('#6b4226')]]) cabo(fonte, [[FX + k, yb + 16, -80], [FX + k, yb + 14, -95], [FX + k - 4, yb + 2, -125], [FX + k - 10, yb + 2, -190]], 1.5, m);
const chao = new T.Mesh(new T.CircleGeometry(900, 64), new T.ShadowMaterial({ opacity: 0.22 })); chao.rotation.x = -Math.PI / 2; chao.position.y = -A / 2 - 0.85; chao.receiveShadow = true; cena.add(chao);

const itens = [
  ['Entrada de 5 V', VIA(0, .5) + H, 104, 11], ['Fitas da frente, 1 e 2', VIA(1, 2.5) + H, 104, 11], ['Fitas de trás, 1 e 2', VIA(2, 2.5) + H, 104, 11],
  ['Fusíveis, um por saída', 10.7 + H, 91, 20],
  ['Proteção contra polo invertido', 48, 74, 3], ['ESP32-C6-MINI-1U', 9.6, 56, 4], ['Conector da tela', rx, 22.5, 7],
  ['USB-C', XU + H, 2, 4], ['MODO', XM + H, 4, 5], ['CONFIG', XG + H, 4, 5], ['Luz de cada fusível', XL[1] + H, 1, 4], ['Rede cabeada, opcional', cr, 88, 19], ['GRAVAR e RESET, internos', 34, 28.5, 3],
];
const camadaPinos = document.getElementById('pinos'), legenda = document.getElementById('legenda');
const pinos = itens.map(([nome, x, z, h], i) => {
  const d = document.createElement('span'); d.textContent = i + 1; camadaPinos.appendChild(d);
  const li = document.createElement('li'); li.textContent = nome; legenda.appendChild(li);
  return { d, p: new T.Vector3(x - H, YB + h, ZP0 + z) };
});
const VISTAS = {
  frente: { cam: [70, 95, 325], alvo: [0, 8, 35] },
  painel: { cam: [14, 10, 250], alvo: [8, 4, 40], solto: true },
  tras: { cam: [-95, 80, -290], alvo: [0, 18, -10], solto: true },
  conjunto: { cam: [40, 400, 440], alvo: [-80, 0, 30], fonte: true },
  fusiveis: { cam: [70, 85, 170], alvo: [14, 0, 48], solto: true },
  aberta: { cam: [265, 235, 255], alvo: [0, -4, -5], corpo: -105, tras: -140, solto: true },
  placa: { cam: [0, 245, 120], alvo: [0, -4, 4], so: true },
};
function vista(nome) {
  const v = VISTAS[nome]; fonte.visible = !!v.fonte;
  camera.position.set(...v.cam); controle.target.set(...v.alvo);
  corpo.visible = tras.visible = frente.visible = plugues.visible = !v.so; if (v.solto) plugues.visible = false; plugues.children[4].visible = !!v.fonte;
  corpo.position.z = v.corpo || 0; tras.position.z = v.tras || 0;
  camadaPinos.hidden = document.getElementById('painel').hidden = !v.so;
  document.querySelectorAll('button').forEach((b) => b.setAttribute('aria-pressed', b.dataset.v === nome));
  ajustar();
}
function ajustar() {
  const l = innerWidth, a = innerHeight; renderizador.setSize(l, a); camera.aspect = l / a;
  camera.fov = l / a < 1.25 ? 32 * 1.25 / (l / a) : 32; camera.updateProjectionMatrix(); controle.update();
}
addEventListener('resize', ajustar);
document.querySelectorAll('button').forEach((b) => { b.onclick = () => vista(b.dataset.v); });
window.vista = vista; vista(new URLSearchParams(location.search).get('v') || 'frente');
(function quadro() {
  controle.update(); renderizador.render(cena, camera);
  if (!camadaPinos.hidden) for (const { d, p } of pinos) {
    const q = p.clone().project(camera); d.style.transform = `translate(${(q.x + 1) / 2 * innerWidth - 11}px, ${(1 - q.y) / 2 * innerHeight - 11}px)`;
  }
  requestAnimationFrame(quadro);
}());
