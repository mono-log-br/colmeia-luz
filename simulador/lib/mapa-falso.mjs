// Um mapa inventado como a API o calcularia: N linhas x M colunas de nichos, N+1 fitas por lado ligadas em
// ziguezague numa saída, uma folga de LEDs na ponta de cada fita (do lado em que ela começa), e o lado de trás
// espelhado (a coluna 1 de quem lê é a da direita de quem embala).

const letra = (i) => {
  let s = '';
  for (let n = i + 1; n > 0; n = Math.floor((n - 1) / 26)) s = String.fromCharCode(65 + ((n - 1) % 26)) + s;
  return s;
};

/**
 * @param {{linhas?: number, colunas?: number, ledsPorNicho?: number, folga?: number, lados?: string[],
 *          limites?: object, versao?: object|null, modulo?: string}} opcoes
 */
export function gerarMapa({
  linhas = 4,
  colunas = 6,
  ledsPorNicho = 9,
  folga = 3,
  lados = ['F', 'T'],
  limites = { brilho: 160, correnteMa: 8000, maPorCanal: 20 },
  versao = null,
  modulo = 'C1 / módulo 1',
} = {}) {
  const porFita = folga + colunas * ledsPorNicho;
  const leds = (linhas + 1) * porFita;

  // Os LEDs da coluna "posicao" (0 = a da esquerda de quem olha aquele lado) na fita k.
  const trecho = (k, posicao) => {
    const inicio = k * porFita;
    // Fitas pares correm da esquerda para a direita; ímpares, da direita para a esquerda.
    const deslocamento = k % 2 === 0 ? folga + posicao * ledsPorNicho : folga + (colunas - 1 - posicao) * ledsPorNicho;
    const primeiro = inicio + deslocamento;
    return [primeiro, primeiro + ledsPorNicho - 1];
  };

  const nichos = [];
  for (let r = 0; r < linhas; r++) {
    for (let c = 0; c < colunas; c++) {
      const nicho = { c: `${letra(r)}${c + 1}` };
      for (const lado of lados) {
        const posicao = lado === 'T' ? colunas - 1 - c : c;
        nicho[lado] = { c: trecho(r, posicao), b: trecho(r + 1, posicao) };
      }
      nichos.push(nicho);
    }
  }
  return {
    dsModulo: modulo,
    saidas: lados.map((lado) => ({ lado, leds })),
    nichos,
    limites,
    versao,
  };
}

export { letra };
