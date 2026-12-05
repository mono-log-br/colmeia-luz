// O mapa e o quadro do protocolo (PROTOCOLO.md), lidos como o firmware os lê (luz_mapa.c), e a grade de nichos
// reconstruída a partir dos códigos (A1, B3...).

export const LADOS = { F: 'frente', T: 'trás' };

function trecho(par, leds) {
  if (!Array.isArray(par) || par.length !== 2) return null;
  const [a, b] = par;
  if (!Number.isInteger(a) || !Number.isInteger(b) || a < 0 || b < 0 || a >= leds || b >= leds) return null;
  return [Math.min(a, b), Math.max(a, b)];
}

/** Lê o mapa. Lança erro se faltar o essencial. Os trechos inválidos são ignorados (e contados). */
export function lerMapa(json) {
  const m = typeof json === 'string' ? JSON.parse(json) : json;
  if (!m || typeof m !== 'object' || !Array.isArray(m.saidas) || !Array.isArray(m.nichos)) {
    throw new Error('mapa sem saidas ou nichos');
  }
  const saidas = m.saidas.map((s) => ({ lado: String(s.lado).toUpperCase(), leds: Number(s.leds) }));
  let trechosIgnorados = 0;
  const nichos = new Map();
  for (const n of m.nichos) {
    if (typeof n.c !== 'string' || n.c === '') throw new Error('nicho sem código');
    const lados = {};
    for (const [chave, valor] of Object.entries(n)) {
      if (chave === 'c' || chave.length !== 1) continue;
      const indice = saidas.findIndex((s) => s.lado === chave);
      if (indice < 0) {
        trechosIgnorados++;
        continue;
      }
      const cima = trecho(valor?.c, saidas[indice].leds);
      const baixo = trecho(valor?.b, saidas[indice].leds);
      if (!cima) trechosIgnorados++;
      if (!baixo) trechosIgnorados++;
      if (cima || baixo) lados[chave] = { saida: indice, cima, baixo };
    }
    nichos.set(n.c.toUpperCase(), { codigo: n.c, lados });
  }
  const lim = m.limites ?? {};
  const numero = (v) => (typeof v === 'number' ? v : -1);
  return {
    modulo: m.dsModulo ?? '',
    saidas,
    nichos,
    limites: { brilho: numero(lim.brilho), correnteMa: numero(lim.correnteMa), maPorCanal: numero(lim.maPorCanal) },
    versao:
      m.versao && typeof m.versao.atual === 'number' && typeof m.versao.minima === 'number'
        ? { atual: m.versao.atual, minima: m.versao.minima, url: m.versao.url ?? '', sha256: m.versao.sha256 ?? '' }
        : null,
    trechosIgnorados,
  };
}

const RITMOS = { F: 'F', P: 'P', L: 'L' };

/** Lê o quadro contra o mapa: o que o mapa não tem é ignorado. */
export function lerQuadro(json, mapa) {
  const q = typeof json === 'string' ? JSON.parse(json) : json;
  if (!q || !Array.isArray(q.acesos)) throw new Error('quadro sem acesos');
  const acesos = [];
  let ignorados = 0;
  for (const a of q.acesos) {
    const nicho = typeof a?.n === 'string' ? mapa.nichos.get(a.n.toUpperCase()) : undefined;
    const lado = typeof a?.l === 'string' ? nicho?.lados[a.l.toUpperCase()] : undefined;
    const t = typeof a?.t === 'string' ? a.t.toUpperCase() : '';
    const r = typeof a?.r === 'string' ? RITMOS[a.r.toUpperCase()] : undefined;
    const cor = typeof a?.c === 'string' && /^#?[0-9a-fA-F]{6}$/.test(a.c) ? a.c.replace('#', '') : null;
    if (!nicho || !lado || (t !== 'M' && t !== 'B') || !r || !cor) {
      ignorados++;
      continue;
    }
    acesos.push({
      nicho: nicho.codigo,
      lado: a.l.toUpperCase(),
      saida: lado.saida,
      moldura: t === 'M',
      rgb: [0, 2, 4].map((i) => parseInt(cor.slice(i, i + 2), 16)),
      ritmo: r,
    });
  }
  return { seq: typeof q.seq === 'number' ? q.seq : 0, acesos, ignorados };
}

/** Linha em letras (A, B, ..., Z, AA...) para o índice (A = 0). */
export function indiceDaLinha(letras) {
  let n = 0;
  for (const c of letras.toUpperCase()) n = n * 26 + (c.charCodeAt(0) - 64);
  return n - 1;
}

/**
 * A grade a partir dos códigos: linhas de cima para baixo (pela letra), colunas da esquerda de quem lê (pelo
 * número). Códigos que não são letra+número ficam em "outros".
 */
export function montarGrade(codigos) {
  const linhas = new Map();
  let colunas = 0;
  const outros = [];
  for (const codigo of codigos) {
    const m = /^([A-Za-z]+)(\d+)$/.exec(codigo);
    if (!m) {
      outros.push(codigo);
      continue;
    }
    const letras = m[1].toUpperCase();
    const coluna = Number(m[2]);
    if (coluna < 1) {
      outros.push(codigo);
      continue;
    }
    if (!linhas.has(letras)) linhas.set(letras, new Map());
    linhas.get(letras).set(coluna, codigo);
    colunas = Math.max(colunas, coluna);
  }
  const ordem = [...linhas.keys()].sort((a, b) => indiceDaLinha(a) - indiceDaLinha(b));
  return {
    linhas: ordem,
    colunas,
    celula: (linha, coluna) => linhas.get(ordem[linha])?.get(coluna + 1) ?? null,
    outros,
  };
}
