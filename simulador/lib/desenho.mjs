// O desenho, como o do firmware (luz_desenho.c): do mapa, do quadro e do relógio para os LEDs de cada saída,
// com os ritmos, o teto de brilho por canal, o teto de corrente total e os sinais na saída 0: nos 3 primeiros
// LEDs, o de conectando como 4 bolinhas âmbar em maré pela fita de cima, e ao conectar a fita de cima inteira
// piscando verde.

export const SINAL = { APAGADO: 'apagado', CONFIGURACAO: 'configuracao', CONECTANDO: 'conectando', ATUALIZANDO: 'atualizando', CONECTOU: 'conectou' };
export const LEDS_SINAL = 3;
export const MARE = { bolinhas: 4, passo: 2, cicloMs: 3240, minLeds: 12 };

const resto = (a, b) => ((a % b) + b) % b;

export function ritmoAceso(ritmo, agoraMs) {
  if (ritmo === 'P') return resto(agoraMs, 500) < 250;
  if (ritmo === 'L') return resto(agoraMs, 2000) < 1000;
  return true;
}

export function sinalCor(sinal, agoraMs) {
  switch (sinal) {
    case SINAL.CONFIGURACAO: {
      const f = resto(agoraMs, 3000);
      const nivel = f < 1500 ? f : 3000 - f;
      return [0, 0, Math.trunc(38 + ((255 - 38) * nivel) / 1500)];
    }
    case SINAL.CONECTANDO:
      return ritmoAceso('L', agoraMs) ? [0xff, 0x8c, 0] : [0, 0, 0];
    case SINAL.ATUALIZANDO:
      return [0, 0xff, 0xff];
    case SINAL.CONECTOU:
      return ritmoAceso('P', agoraMs) ? [0, 0xff, 0] : [0, 0, 0];
    default:
      return [0, 0, 0];
  }
}

/** Os LEDs da fita de cima da saída 0: do 0 ao último trecho de cima que não é o de baixo de outro nicho. */
export function fitaCima(mapa) {
  if (!mapa) return 0;
  const lados = [...mapa.nichos.values()].flatMap((n) => Object.values(n.lados)).filter((l) => l.saida === 0);
  const toca = (a, b) => Math.min(...a) <= Math.max(...b) && Math.min(...b) <= Math.max(...a);
  let ultimo = -1;
  for (const { cima } of lados) {
    if (!cima || Math.max(...cima) <= ultimo) continue;
    if (lados.some((l) => l.baixo && toca(cima, l.baixo))) continue;
    ultimo = Math.max(...cima);
  }
  return ultimo + 1;
}

// cubic-bezier(.65, 0, .35, 1), como no firmware: bissecção do x para o t, e o y do t.
function suave(x) {
  let lo = 0;
  let hi = 1;
  let t = x;
  for (let i = 0; i < 24; i++) {
    t = (lo + hi) / 2;
    const u = 1 - t;
    if (3 * u * u * t * 0.65 + 3 * u * t * t * 0.35 + t * t * t < x) lo = t;
    else hi = t;
  }
  const u = 1 - t;
  return 3 * u * t * t + t * t * t;
}

/** Onde está a bolinha (0 = a da esquerda) da maré, em milésimos de LED, numa fita de "leds" LEDs. */
export function marePosicao(bolinha, agoraMs, leds) {
  const i = bolinha;
  const esquerda = i * MARE.passo * 1000;
  const direita = (leds - 1 - (MARE.bolinhas - 1 - i) * MARE.passo) * 1000;
  const x = (resto(agoraMs, MARE.cicloMs) * 100) / MARE.cicloMs;
  const [sai, chega, volta, fim] = [9 - 3 * i, 50 - 3 * i, 50 + 3 * i, 91 + 3 * i];
  let p = esquerda;
  if (x >= sai && x < chega) p = esquerda + (direita - esquerda) * suave((x - sai) / (chega - sai));
  else if (x >= chega && x < volta) p = direita;
  else if (x >= volta && x < fim) p = direita + (esquerda - direita) * suave((x - volta) / (fim - volta));
  return Math.trunc(p + 0.5);
}

/** A maré nos "leds" primeiros LEDs de buf (vale o maior de cada canal). */
export function mareDesenhar(agoraMs, cor, buf, leds) {
  const somar = (led, milesimos) => {
    if (led < 0 || led >= leds || milesimos <= 0) return;
    for (let c = 0; c < 3; c++) buf[led * 3 + c] = Math.max(buf[led * 3 + c], Math.trunc((cor[c] * milesimos) / 1000));
  };
  for (let i = 0; i < MARE.bolinhas; i++) {
    const p = marePosicao(i, agoraMs, leds);
    somar(Math.trunc(p / 1000), 1000 - (p % 1000));
    somar(Math.trunc(p / 1000) + 1, p % 1000);
  }
}

const menorTeto = (a, b) => (a < 0 ? b : b < 0 ? a : Math.min(a, b));

/** O menor teto entre o do mapa e o do aparelho (no simulador, os padrões do Kconfig). */
export function limitesEfetivos(mapa, aparelho = { brilho: 160, correnteMa: 8000, maPorCanal: 20 }) {
  const m = mapa ?? { brilho: -1, correnteMa: -1, maPorCanal: -1 };
  return {
    brilho: Math.min(255, menorTeto(m.brilho, aparelho.brilho)),
    correnteMa: menorTeto(m.correnteMa, aparelho.correnteMa),
    maPorCanal: m.maPorCanal > 0 ? m.maPorCanal : aparelho.maPorCanal,
  };
}

function acender(buf, intervalo, rgb) {
  if (!intervalo) return;
  for (let i = intervalo[0]; i <= intervalo[1] && i * 3 < buf.length; i++) {
    for (let c = 0; c < 3; c++) buf[i * 3 + c] = Math.max(buf[i * 3 + c], rgb[c]);
  }
}

// Os tetos de brilho e de corrente sobre o que já está desenhado.
function aplicarTetos(saidas, limites) {
  const brilho = limites?.brilho ?? -1;
  let soma = 0;
  for (const buf of saidas) {
    for (let i = 0; i < buf.length; i += 3) {
      const maior = Math.max(buf[i], buf[i + 1], buf[i + 2]);
      if (brilho >= 0 && maior > brilho) {
        for (let c = 0; c < 3; c++) buf[i + c] = Math.trunc((buf[i + c] * brilho) / maior);
      }
      soma += buf[i] + buf[i + 1] + buf[i + 2];
    }
  }
  const ma = limites?.maPorCanal > 0 ? limites.maPorCanal : 20;
  let correnteX255 = soma * ma;
  if (limites && limites.correnteMa >= 0 && correnteX255 > limites.correnteMa * 255) {
    const teto = limites.correnteMa * 255;
    let nova = 0;
    for (const buf of saidas) {
      for (let i = 0; i < buf.length; i++) {
        buf[i] = Math.floor((buf[i] * teto) / correnteX255);
        nova += buf[i];
      }
    }
    correnteX255 = nova * ma;
  }
  return { saidas, correnteMa: Math.floor(correnteX255 / 255) };
}

export const TESTE = { corMs: 1000 };

/** O teste das fitas (BOOT): todos os LEDs em vermelho, verde e azul, um de cada vez, sem mapa. */
export function testeDesenhar({ decorridoMs, limites, leds }) {
  const canal = Math.trunc(resto(decorridoMs, 3 * TESTE.corMs) / TESTE.corMs);
  const saidas = leds.map((n) => new Uint8Array(n * 3).map((_, i) => (i % 3 === canal ? 0xff : 0)));
  return aplicarTetos(saidas, limites);
}

/**
 * @param {number} [opcoes.fitaCima] os LEDs da fita de cima (fitaCima do último mapa); 0 = não se sabe
 * @returns {{saidas: Uint8Array[], correnteMa: number}} um Uint8Array (R, G, B por LED) por saída.
 */
export function desenhar({ mapa, quadro, sinal, agoraMs, limites, leds, fitaCima: cima = 0 }) {
  const saidas = leds.map((n) => new Uint8Array(n * 3));
  let algumNicho = false;
  if (mapa && quadro) {
    for (const a of quadro.acesos) {
      if (!ritmoAceso(a.ritmo, agoraMs) || a.saida >= saidas.length) continue;
      const lado = mapa.nichos.get(a.nicho.toUpperCase())?.lados[a.lado];
      if (!lado) continue;
      acender(saidas[a.saida], lado.baixo, a.rgb);
      if (a.moldura) acender(saidas[a.saida], lado.cima, a.rgb);
      if (a.rgb.some((v) => v > 0) && (lado.baixo || (a.moldura && lado.cima))) algumNicho = true;
    }
  }
  const naFita = saidas.length > 0 ? Math.min(cima, saidas[0].length / 3) : 0;
  if (!algumNicho && sinal === SINAL.CONECTANDO && naFita >= MARE.minLeds) {
    mareDesenhar(agoraMs, [0xff, 0x8c, 0], saidas[0], naFita);
  } else if (!algumNicho && sinal === SINAL.CONECTOU && naFita >= MARE.minLeds) {
    const cor = sinalCor(sinal, agoraMs);
    for (let i = 0; i < naFita; i++) saidas[0].set(cor, i * 3);
  } else if (!algumNicho && sinal && sinal !== SINAL.APAGADO && saidas.length > 0) {
    const cor = sinalCor(sinal, agoraMs);
    for (let i = 0; i < LEDS_SINAL && i * 3 < saidas[0].length; i++) saidas[0].set(cor, i * 3);
  }
  return aplicarTetos(saidas, limites);
}
