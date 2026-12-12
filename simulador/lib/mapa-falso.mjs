// Um mapa inventado como a API o calcularia: N linhas x M colunas de nichos, N+1 fitas por lado ligadas em
// ziguezague numa saída, uma folga de LEDs na ponta de cada fita (do lado em que ela começa). Como na API
// (MapaLuz.cs), as fitas de trás começam no mesmo canto da estante e seguem o mesmo caminho: os índices são os da
// frente, e quem embala vê a coluna 1 à direita (o espelho fica só no desenho).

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
  limites = { brilho: 60, correnteMa: 8000, maPorCanal: 20 },
  versao = null,
  modulo = 'C1 / módulo 1',
} = {}) {
  const porFita = folga + colunas * ledsPorNicho;
  const leds = (linhas + 1) * porFita;

  // Os LEDs da coluna "posicao" (0 = a da esquerda de quem lê, na frente) na fita k.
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
        nicho[lado] = { c: trecho(r, c), b: trecho(r + 1, c) };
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
