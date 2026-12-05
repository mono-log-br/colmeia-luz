// Desenha a estante no terminal, dos dois lados (frente como quem lê; trás espelhada, como quem embala), com as
// cores de verdade (ANSI 24 bits). Cada fita é uma linha; cada nicho é o vão entre duas fitas, e a cor de cada
// trecho vem dos LEDs desenhados (o mesmo buffer que iria para a fita), então a fita do meio mostra o que a
// estante mostraria.

import { montarGrade } from './mapa.mjs';
import { LEDS_SINAL } from './desenho.mjs';

const LARGURA = 7; // caracteres por coluna
const RESET = '\x1b[0m';
const cor = ([r, g, b]) => `\x1b[38;2;${r};${g};${b}m`;
const CINZA = '\x1b[38;5;240m';
const FRACO = '\x1b[2m';

function corDoTrecho(buf, intervalo) {
  if (!intervalo || !buf) return null;
  // A cor do trecho: o maior de cada canal entre os LEDs dele (tudo igual quando o mapa está certo).
  const rgb = [0, 0, 0];
  for (let i = intervalo[0]; i <= intervalo[1] && i * 3 < buf.length; i++) {
    for (let c = 0; c < 3; c++) rgb[c] = Math.max(rgb[c], buf[i * 3 + c]);
  }
  return rgb.some((v) => v > 0) ? rgb : null;
}

function realcar(rgb) {
  // No terminal, o brilho limitado (160) parece apagado: estica a cor até o canal maior chegar a 255.
  const maior = Math.max(...rgb);
  return maior === 0 ? rgb : rgb.map((v) => Math.round((v * 255) / maior));
}

function segmento(rgb) {
  const miolo = '━'.repeat(LARGURA - 2);
  return rgb ? ` ${cor(realcar(rgb))}${miolo}${RESET} ` : ` ${CINZA}${'─'.repeat(LARGURA - 2)}${RESET} `;
}

/** As linhas de texto de um lado da estante. */
export function desenharLado(mapa, lado, saidas) {
  const grade = montarGrade([...mapa.nichos.values()].filter((n) => n.lados[lado]).map((n) => n.codigo));
  const indiceSaida = mapa.saidas.findIndex((s) => s.lado === lado);
  const buf = saidas[indiceSaida];
  const espelhar = lado === 'T';
  const colunas = [...Array(grade.colunas).keys()];
  if (espelhar) colunas.reverse();
  const nicho = (r, c) => {
    const codigo = grade.celula(r, c);
    return codigo ? mapa.nichos.get(codigo.toUpperCase()).lados[lado] : null;
  };
  const linhas = [];
  for (let k = 0; k <= grade.linhas.length; k++) {
    let texto = `${FRACO}fita ${String(k).padEnd(2)}${RESET}`;
    for (const c of colunas) {
      // A fita k é o cima da linha k e o baixo da linha k-1.
      const cima = k < grade.linhas.length ? corDoTrecho(buf, nicho(k, c)?.cima) : null;
      const baixo = k > 0 ? corDoTrecho(buf, nicho(k - 1, c)?.baixo) : null;
      const rgb = cima && baixo ? cima.map((v, i) => Math.max(v, baixo[i])) : cima ?? baixo;
      texto += segmento(rgb);
    }
    linhas.push(texto);
    if (k < grade.linhas.length) {
      let nomes = '        ';
      for (const c of colunas) nomes += (grade.celula(k, c) ?? '').padStart(4).padEnd(LARGURA);
      linhas.push(nomes);
    }
  }
  if (grade.outros.length) linhas.push(`${FRACO}fora da grade: ${grade.outros.join(', ')}${RESET}`);
  return linhas;
}

/** O sinal do aparelho (3 primeiros LEDs da saída 0) como texto colorido. */
export function desenharSinal(saidas) {
  const buf = saidas[0];
  let texto = '';
  for (let i = 0; i < LEDS_SINAL; i++) {
    const rgb = buf ? [buf[i * 3], buf[i * 3 + 1], buf[i * 3 + 2]] : [0, 0, 0];
    texto += rgb.some((v) => v > 0) ? `${cor(realcar(rgb))}●${RESET}` : `${CINZA}○${RESET}`;
  }
  return texto;
}

/** A tela inteira. */
export function desenharTela({ mapa, saidas, estado }) {
  const linhas = [];
  linhas.push(`\x1b[1mLuz da colmeia (simulador)\x1b[0m  ${estado.modulo ?? ''}`);
  linhas.push('');
  if (mapa) {
    for (const s of mapa.saidas) {
      const titulo = s.lado === 'F' ? 'FRENTE (leitura)' : s.lado === 'T' ? 'TRÁS (embalagem, espelhada)' : s.lado;
      linhas.push(`\x1b[1m${titulo}\x1b[0m  ${FRACO}${s.leds} LEDs${RESET}`);
      linhas.push(...desenharLado(mapa, s.lado, saidas));
      linhas.push('');
    }
  } else {
    linhas.push(`${FRACO}(sem mapa: nada acende)${RESET}`, '');
  }
  linhas.push(`sinal ${desenharSinal(saidas)}  ${estado.linha}`);
  return linhas;
}
