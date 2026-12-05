// O desenho, como o do firmware (luz_desenho.c): do mapa, do quadro e do relógio para os LEDs de cada saída,
// com os ritmos, o teto de brilho por canal, o teto de corrente total e os sinais nos 3 primeiros LEDs da
// saída 0.

export const SINAL = { APAGADO: 'apagado', CONFIGURACAO: 'configuracao', CONECTANDO: 'conectando', ATUALIZANDO: 'atualizando' };
export const LEDS_SINAL = 3;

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
    default:
      return [0, 0, 0];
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

/**
 * @returns {{saidas: Uint8Array[], correnteMa: number}} um Uint8Array (R, G, B por LED) por saída.
 */
export function desenhar({ mapa, quadro, sinal, agoraMs, limites, leds }) {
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
  if (!algumNicho && sinal && sinal !== SINAL.APAGADO && saidas.length > 0) {
    const cor = sinalCor(sinal, agoraMs);
    for (let i = 0; i < LEDS_SINAL && i * 3 < saidas[0].length; i++) saidas[0].set(cor, i * 3);
  }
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
