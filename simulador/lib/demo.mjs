// A demo da bancada (firmware/components/luz/luz_demo.c, toque curto no BOOT): um nicho aceso corre na diagonal
// pela grade, quica nas bordas e troca de cor a cada batida; quando acerta um canto em cheio, a colmeia inteira acende
// por um passo. Tudo sai do tempo desde que a demo ligou.

export const DEMO = { passoMs: 350 };

const CORES = [
  [0xff, 0x00, 0x00], [0xff, 0xff, 0x00], [0x00, 0xff, 0x00],
  [0x00, 0xff, 0xff], [0x00, 0x00, 0xff], [0xff, 0x00, 0xff],
];

/** Linha e coluna (0 = A, 0 = coluna 1) de um código letra+número, ou null. */
export function posicaoDoCodigo(codigo) {
  const m = /^([A-Za-z]+)(\d+)$/.exec(codigo ?? '');
  if (!m || Number(m[2]) < 1) return null;
  let linha = 0;
  for (const c of m[1].toUpperCase()) linha = linha * 26 + (c.charCodeAt(0) - 64);
  return { linha: linha - 1, coluna: Number(m[2]) - 1 };
}

/** Onde está, no passo n, quem anda e volta entre 0 e tamanho-1 (começa em "inicio", indo para cima). */
export function quique(passo, inicio, tamanho) {
  if (tamanho <= 1 || passo < 0) return 0;
  const volta = 2 * (tamanho - 1);
  const p = (passo + inicio) % volta;
  return p < tamanho ? p : volta - p;
}

/** Quantas vezes já bateu numa ponta até o passo n (contando o próprio passo). */
export function batidas(passo, inicio, tamanho) {
  if (tamanho <= 1 || passo < 0) return 0;
  return Math.floor((passo + inicio) / (tamanho - 1)) - Math.floor(inicio / (tamanho - 1));
}

/** O quadro da demo (no formato de lerQuadro) para o mapa lido, decorridoMs depois de ligar. */
export function demoQuadro(mapa, decorridoMs) {
  const acesos = [];
  if (!mapa || decorridoMs < 0) return { seq: 0, acesos, ignorados: 0 };
  const posicoes = [];
  for (const nicho of mapa.nichos.values()) {
    const p = posicaoDoCodigo(nicho.codigo);
    if (p) posicoes.push({ nicho, ...p });
  }
  if (!posicoes.length) return { seq: 0, acesos, ignorados: 0 };
  const linMin = Math.min(...posicoes.map((p) => p.linha));
  const colMin = Math.min(...posicoes.map((p) => p.coluna));
  const linhas = Math.max(...posicoes.map((p) => p.linha)) - linMin + 1;
  const colunas = Math.max(...posicoes.map((p) => p.coluna)) - colMin + 1;

  const passo = Math.floor(decorridoMs / DEMO.passoMs);
  const inicioColuna = colunas > 2 ? 1 : 0;
  const x = quique(passo, inicioColuna, colunas);
  const y = quique(passo, 0, linhas);
  const rgb = CORES[(batidas(passo, inicioColuna, colunas) + batidas(passo, 0, linhas)) % CORES.length];
  const canto = passo > 0 && colunas > 1 && linhas > 1 && (x === 0 || x === colunas - 1) && (y === 0 || y === linhas - 1);

  for (const p of posicoes) {
    if (!canto && (p.linha - linMin !== y || p.coluna - colMin !== x)) continue;
    for (const [lado, l] of Object.entries(p.nicho.lados)) {
      acesos.push({ nicho: p.nicho.codigo, lado, saida: l.saida, moldura: true, rgb: [...rgb], ritmo: 'F' });
    }
  }
  return { seq: 0, acesos, ignorados: 0 };
}
