// Leitor incremental de Server-Sent Events (formato do WHATWG): o mesmo comportamento do luz_sse.c do
// firmware. Recebe texto em pedaços de qualquer tamanho e chama aoEvento(tipo, dados) a cada evento completo.

export class LeitorSse {
  /**
   * @param {{aoEvento: (tipo: string, dados: string) => void, aoRetry?: (ms: number) => void,
   *          capacidade?: number}} opcoes
   */
  constructor({ aoEvento, aoRetry = () => {}, capacidade = 64 * 1024 }) {
    this.aoEvento = aoEvento;
    this.aoRetry = aoRetry;
    this.capacidade = capacidade;
    this.descartados = 0;
    this.reiniciar();
  }

  reiniciar() {
    this.linha = '';
    this.ultimoCr = false;
    this.limparEvento();
  }

  limparEvento() {
    this.tipo = '';
    this.dados = [];
    this.tamanho = 0;
  }

  alimentar(texto) {
    let inicio = 0;
    for (let i = 0; i < texto.length; i++) {
      const c = texto[i];
      if (c === '\n' && this.ultimoCr) {
        // O LF de um CRLF (o CR pode ter vindo no fim do pedaço anterior).
        this.ultimoCr = false;
        inicio = i + 1;
        continue;
      }
      this.ultimoCr = false;
      if (c !== '\r' && c !== '\n') continue;
      const linha = this.linha + texto.slice(inicio, i);
      this.linha = '';
      this.processarLinha(linha);
      this.ultimoCr = c === '\r';
      inicio = i + 1;
    }
    this.linha += texto.slice(inicio);
  }

  processarLinha(linha) {
    if (linha === '') {
      this.despachar();
      return;
    }
    if (linha[0] === ':') return; // comentário
    const doisPontos = linha.indexOf(':');
    let campo = linha;
    let valor = '';
    if (doisPontos >= 0) {
      campo = linha.slice(0, doisPontos);
      valor = linha.slice(doisPontos + 1);
      if (valor[0] === ' ') valor = valor.slice(1);
    }
    if (campo === 'data') {
      this.dados.push(valor);
      this.tamanho += valor.length + 1;
    } else if (campo === 'event') {
      this.tipo = valor;
    } else if (campo === 'retry') {
      if (/^\d+$/.test(valor)) this.aoRetry(Number(valor));
    }
    // "id" e campos desconhecidos: ignorados.
  }

  despachar() {
    if (this.dados.length > 0) {
      if (this.tamanho > this.capacidade) {
        this.descartados++;
      } else {
        this.aoEvento(this.tipo || 'message', this.dados.join('\n'));
      }
    }
    this.limparEvento();
  }
}
