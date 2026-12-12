import * as T from 'three';
import { STLLoader } from 'three/examples/jsm/loaders/STLLoader.js';
import { VRMLLoader } from 'three/examples/jsm/loaders/VRMLLoader.js';
import { OrbitControls } from 'three/examples/jsm/controls/OrbitControls.js';
import { RoomEnvironment } from 'three/examples/jsm/environments/RoomEnvironment.js';
import base from './base.stl';
import tampa from './tampa.stl';
import placa from './placa.wrl';

const r = new T.WebGLRenderer({ antialias: true, preserveDrawingBuffer: true });
r.shadowMap.enabled = true; r.shadowMap.type = T.PCFSoftShadowMap;
r.toneMapping = T.ACESFilmicToneMapping; r.toneMappingExposure = 0.95;
document.body.appendChild(r.domElement);
const cena = new T.Scene(); cena.background = new T.Color('#dfe2e6');
cena.environment = new T.PMREMGenerator(r).fromScene(new RoomEnvironment(), 0.04).texture; cena.environmentIntensity = 0.55;
const camera = new T.PerspectiveCamera(30, 1, 5, 2000);
const controle = new OrbitControls(camera, r.domElement);
const sol = new T.DirectionalLight('#fff', 2); sol.position.set(-90, 190, 120); sol.castShadow = true;
sol.shadow.mapSize.set(2048, 2048); sol.shadow.radius = 5; sol.shadow.bias = -0.0005;
Object.assign(sol.shadow.camera, { left: -120, right: 120, top: 120, bottom: -120 }); cena.add(sol);
const chao = new T.Mesh(new T.PlaneGeometry(900, 900), new T.ShadowMaterial({ opacity: 0.22 }));
chao.rotation.x = -Math.PI / 2; chao.receiveShadow = true; cena.add(chao);

// z da placa vira altura; centro da placa na origem
const peca = (geometria, cor) => {
  geometria.computeVertexNormals();
  const m = new T.Mesh(geometria, new T.MeshStandardMaterial({ color: cor, roughness: 0.75, flatShading: true }));
  m.castShadow = m.receiveShadow = true;
  return m;
};
const ler = (b) => new STLLoader().parse(b.buffer.slice(b.byteOffset, b.byteOffset + b.byteLength));
const tudo = new T.Group(); tudo.rotation.x = -Math.PI / 2; tudo.position.set(-44, 6.8, -26); cena.add(tudo);
const gBase = peca(ler(base), '#2b2e33'); tudo.add(gBase);
const gTampa = peca(ler(tampa).rotateX(Math.PI), '#3a3e45'); tudo.add(gTampa);
const gPlaca = new VRMLLoader().parse(placa); tudo.add(gPlaca);
gPlaca.traverse((o) => { if (o.isMesh) { o.castShadow = o.receiveShadow = true; } });

// tela acesa, só ilustração
const c = document.createElement('canvas'); c.width = 640; c.height = 344; const g = c.getContext('2d');
g.fillStyle = '#10141a'; g.fillRect(0, 0, 640, 344); g.fillStyle = '#4ade80'; g.beginPath(); g.arc(60, 82, 16, 0, 7); g.fill();
g.fillStyle = '#fff'; g.font = '600 52px "Segoe UI"'; g.fillText('Conectada', 96, 100);
g.fillStyle = '#b9c2cc'; g.font = '40px "Segoe UI"'; g.fillText('Módulo 1', 44, 190); g.fillText('Wi-Fi ótimo', 44, 260);
const tx = new T.CanvasTexture(c); tx.colorSpace = T.SRGBColorSpace;
const tela = new T.Mesh(new T.PlaneGeometry(32, 17.2), new T.MeshBasicMaterial({ map: tx, toneMapped: false }));
tela.position.set(19.6, -12.1, 14.3); tudo.add(tela);

const VISTAS = { fechada: [[-70, 110, 150], 0, [0, 6, 0]], fundo: [[-110, 75, -130], 0, [0, 8, 0]], aberta: [[-95, 130, 190], 34, [0, 24, 0]] };
const q = new URLSearchParams(location.search).get('v');
const ver = (v) => {
  const [p, sobe, alvo] = VISTAS[v] || VISTAS.fechada;
  camera.position.set(...p); controle.target.set(...alvo); controle.update();
  gTampa.position.z = sobe; gPlaca.position.z = (sobe ? 14 : 0) - 0.8;   // o KiCad exporta com z = 0 no meio da placa
  tela.position.z = 14.3 + (sobe ? 14 : 0);
};
ver(q);
const medir = () => { r.setSize(innerWidth, innerHeight); camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); };
medir(); addEventListener('resize', medir);
addEventListener('keydown', (e) => ver(['fechada', 'fundo', 'aberta'][e.key - 1]));
r.setAnimationLoop(() => { controle.update(); r.render(cena, camera); });
