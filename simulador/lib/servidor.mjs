// Um servidor falso do protocolo (PROTOCOLO.md), para testar o simulador e o firmware sem a API: pareamento com
// um código fixo, o fluxo com o mapa de 4 x 6 e quadros que passam pelos estados do nicho, o batimento, e
// opções para desligar o fluxo (404), encerrar a conexão de tempos em tempos e mandar o retry:. Em /bancada, uma
// página para escolher à mão o que acende (estudar cor, trecho e ritmo de cada estado na fita de verdade).

import http from 'node:http';
import { readFile } from 'node:fs/promises';
import { fileURLToPath } from 'node:url';
import { gerarMapa } from './mapa-falso.mjs';

/** Os quadros da demonstração (nichos inventados de um módulo 4 x 6), na ordem, com os estados da tabela do
 * PROTOCOLO.md: ponha aqui, tire daqui, COMPLETO (leve para a mesa) e RETIDO. */
export const CENARIO = [
  { nome: 'nada aceso', acesos: [] },
  { nome: 'ponha aqui A2', acesos: [{ n: 'A2', l: 'F', t: 'M', c: 'FFFFFF', r: 'F' }] },
  {
    nome: 'ponha aqui B4; A2 completo',
    acesos: [
      { n: 'B4', l: 'F', t: 'M', c: 'FFFFFF', r: 'F' },
      { n: 'A2', l: 'T', t: 'B', c: '00FF00', r: 'F' },
    ],
  },
  {
    nome: 'tire daqui B4; A2 completo',
    acesos: [
      { n: 'B4', l: 'F', t: 'M', c: 'FF8C00', r: 'P' },
      { n: 'A2', l: 'T', t: 'B', c: '00FF00', r: 'F' },
    ],
  },
  {
    nome: 'A2 e C1 completos (leve para a mesa)',
    acesos: [
      { n: 'A2', l: 'T', t: 'B', c: '00FF00', r: 'F' },
      { n: 'C1', l: 'T', t: 'B', c: '00FF00', r: 'F' },
    ],
  },
  {
    nome: 'D6 retido; B3 e B5 completos',
    acesos: [
      { n: 'D6', l: 'F', t: 'B', c: 'FF0000', r: 'L' },
      { n: 'D6', l: 'T', t: 'B', c: 'FF0000', r: 'L' },
      { n: 'B3', l: 'T', t: 'B', c: '00FF00', r: 'F' },
      { n: 'B5', l: 'T', t: 'B', c: '00FF00', r: 'F' },
    ],
  },
];

const PAGINA_BANCADA = fileURLToPath(new URL('../bancada.html', import.meta.url));

const normalizarCodigo = (c) => String(c ?? '').replace(/-/g, '').toUpperCase();

function problema(res, status, title, detail) {
  res.writeHead(status, { 'Content-Type': 'application/problem+json; charset=utf-8' });
  res.end(JSON.stringify({ type: `https://httpstatuses.io/${status}`, title, status, detail }));
}

/**
 * @param {object} opcoes
 * @param {string} [opcoes.codigo] o código de pareamento aceito
 * @param {string} [opcoes.token] o token devolvido e aceito
 * @param {number} [opcoes.quadroMs] de quanto em quanto tempo o cenário anda (0: não anda)
 * @param {number} [opcoes.batimentoMs] batimento depois de tanto tempo sem outro evento
 * @param {number} [opcoes.duracaoMaxMs] encerra cada conexão depois disso (0: nunca)
 * @param {number|null} [opcoes.retryMs] manda "retry:" no começo de cada conexão
 * @param {boolean} [opcoes.soFrente] colmeia encostada na parede: só a saída F (o que é de T vai para F)
 * @param {boolean} [opcoes.desligado] o fluxo responde 404
 * @param {object|null} [opcoes.versao] {atual, minima, url, sha256} publicada no mapa
 * @param {string|null} [opcoes.arquivoBin] o .bin servido em /colmeia-luz.bin
 * @param {number} [opcoes.linhas] linhas de nichos do módulo (fitas por lado: linhas + 1)
 * @param {number} [opcoes.colunas] colunas de nichos
 * @param {number} [opcoes.ledsPorNicho] LEDs de cada nicho numa fita
 * @param {number} [opcoes.folga] LEDs sem nicho no começo de cada fita
 */
export function criarServidorFalso({
  codigo = 'ABCD-2345',
  token = 'token-falso-de-teste',
  quadroMs = 3000,
  batimentoMs = 25_000,
  duracaoMaxMs = 0,
  retryMs = null,
  soFrente = false,
  desligado = false,
  versao = null,
  arquivoBin = null,
  linhas = 4,
  colunas = 6,
  ledsPorNicho = 9,
  folga = 3,
} = {}) {
  const mapa = gerarMapa({ linhas, colunas, ledsPorNicho, folga, lados: soFrente ? ['F'] : ['F', 'T'], versao });
  const conexoes = new Set();
  const estatisticas = { pareamentos: 0, conexoes: 0, headers: [], recusas: 0 };
  const errosPorIp = new Map();
  let passo = 0;
  // O quadro escolhido à mão em /bancada: enquanto houver, o cenário não anda.
  let quadroManual = null;

  function quadroAtual(seq) {
    const base = quadroManual ?? CENARIO[passo % CENARIO.length].acesos;
    const acesos = base.map((a) => (soFrente && a.l === 'T' ? { ...a, l: 'F' } : a));
    return { seq, acesos };
  }

  function mandar(conexao, tipo, dados) {
    conexao.res.write(`event: ${tipo}\ndata: ${JSON.stringify(dados)}\n\n`);
    clearTimeout(conexao.batimento);
    if (batimentoMs > 0) {
      conexao.batimento = setTimeout(() => mandar(conexao, 'batimento', {}), batimentoMs);
    }
  }

  function mandarQuadro(conexao) {
    conexao.seq++;
    mandar(conexao, 'quadro', quadroAtual(conexao.seq));
  }

  function encerrar(conexao) {
    clearTimeout(conexao.batimento);
    clearTimeout(conexao.fim);
    conexoes.delete(conexao);
    conexao.res.end();
  }

  const avancar = quadroMs > 0
    ? setInterval(() => {
        if (quadroManual) return;
        passo++;
        for (const c of conexoes) mandarQuadro(c);
      }, quadroMs)
    : null;

  const servidor = http.createServer(async (req, res) => {
    const url = new URL(req.url, 'http://localhost');
    if (req.method === 'POST' && url.pathname === '/api/AparelhoLuz/pareamento') {
      const ip = req.socket.remoteAddress;
      const erros = (errosPorIp.get(ip) ?? []).filter((t) => Date.now() - t < 60_000);
      if (erros.length >= 10) {
        problema(res, 429, 'Muitas tentativas', 'Tentativas demais deste endereço. Espere um minuto.');
        return;
      }
      let corpo = '';
      for await (const pedaco of req) corpo += pedaco;
      let dados = {};
      try {
        dados = JSON.parse(corpo);
      } catch {
        // corpo inválido: cai no código errado
      }
      if (normalizarCodigo(dados.dsCodigo) !== normalizarCodigo(codigo)) {
        errosPorIp.set(ip, [...erros, Date.now()]);
        problema(res, 400, 'Código inválido', 'Código errado ou vencido. Gere outro na tela Luzes da colmeia.');
        return;
      }
      estatisticas.pareamentos++;
      estatisticas.ultimoPareamento = dados;
      res.writeHead(200, { 'Content-Type': 'application/json; charset=utf-8' });
      res.end(JSON.stringify({ token, dsCliente: 'Cliente de exemplo', dsGalpao: 'Galpão de teste', dsModulo: mapa.dsModulo }));
      return;
    }

    if (req.method === 'GET' && url.pathname === '/api/AparelhoLuz/eventos') {
      estatisticas.headers.push({ token: req.headers['x-aparelho-token'], versao: req.headers['x-aparelho-versao'], accept: req.headers.accept });
      if (req.headers['x-aparelho-token'] !== token) {
        estatisticas.recusas++;
        problema(res, 401, 'Não autorizado', 'Aparelho desconhecido ou desconectado.');
        return;
      }
      if (desligado) {
        problema(res, 404, 'Fluxo desligado', 'O fluxo da luz está desligado.');
        return;
      }
      estatisticas.conexoes++;
      res.writeHead(200, {
        'Content-Type': 'text/event-stream; charset=utf-8',
        'Cache-Control': 'no-cache',
        'X-Accel-Buffering': 'no',
      });
      const conexao = { res, seq: 0, batimento: null, fim: null };
      conexoes.add(conexao);
      if (retryMs !== null) res.write(`retry: ${retryMs}\n\n`);
      mandar(conexao, 'mapa', mapa);
      mandarQuadro(conexao);
      if (duracaoMaxMs > 0) conexao.fim = setTimeout(() => encerrar(conexao), duracaoMaxMs);
      req.on('close', () => {
        clearTimeout(conexao.batimento);
        clearTimeout(conexao.fim);
        conexoes.delete(conexao);
      });
      return;
    }

    if (url.pathname.startsWith('/bancada')) {
      await bancada(req, res, url.pathname);
      return;
    }

    if (req.method === 'GET' && url.pathname === '/colmeia-luz.bin' && arquivoBin) {
      try {
        const bin = await readFile(arquivoBin);
        res.writeHead(200, { 'Content-Type': 'application/octet-stream', 'Content-Length': bin.length });
        res.end(bin);
      } catch {
        problema(res, 404, 'Sem arquivo', 'O .bin não foi encontrado.');
      }
      return;
    }

    problema(res, 404, 'Não encontrado', `${req.method} ${url.pathname}`);
  });

  /** Liga a página da bancada: o quadro à mão, o teto de brilho e a volta ao cenário. */
  async function bancada(req, res, caminho) {
    const json = (status, dados) => {
      res.writeHead(status, { 'Content-Type': 'application/json; charset=utf-8' });
      res.end(JSON.stringify(dados));
    };
    const lerCorpo = async () => {
      let corpo = '';
      for await (const pedaco of req) corpo += pedaco;
      try {
        return JSON.parse(corpo);
      } catch {
        return null;
      }
    };
    if (req.method === 'GET' && caminho === '/bancada') {
      res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' });
      res.end(await readFile(PAGINA_BANCADA));
      return;
    }
    if (req.method === 'GET' && caminho === '/bancada/mapa') {
      json(200, { mapa, soFrente, conexoes: conexoes.size, manual: quadroManual !== null });
      return;
    }
    if (req.method === 'POST' && caminho === '/bancada/quadro') {
      const dados = await lerCorpo();
      if (!Array.isArray(dados?.acesos)) {
        problema(res, 400, 'Quadro inválido', 'Mande {"acesos": [...]}.');
        return;
      }
      mostrarQuadro(dados.acesos);
      json(200, { conexoes: conexoes.size });
      return;
    }
    if (req.method === 'POST' && caminho === '/bancada/brilho') {
      const dados = await lerCorpo();
      const brilho = Number(dados?.brilho);
      if (!Number.isInteger(brilho) || brilho < 1 || brilho > 255) {
        problema(res, 400, 'Brilho inválido', 'De 1 a 255.');
        return;
      }
      mudarBrilho(brilho);
      json(200, { conexoes: conexoes.size });
      return;
    }
    if (req.method === 'POST' && caminho === '/bancada/cenario') {
      quadroManual = null;
      for (const c of conexoes) mandarQuadro(c);
      json(200, { conexoes: conexoes.size });
      return;
    }
    problema(res, 404, 'Não encontrado', `${req.method} ${caminho}`);
  }

  /** Mostra este quadro em todas as conexões e para o cenário até voltar a ele. */
  function mostrarQuadro(acesos) {
    quadroManual = acesos;
    for (const c of conexoes) mandarQuadro(c);
  }

  /** Troca o teto de brilho: o mapa muda, então vai de novo (o aparelho apaga) e o quadro logo atrás. */
  function mudarBrilho(brilho) {
    mapa.limites = { ...mapa.limites, brilho };
    for (const c of conexoes) {
      mandar(c, 'mapa', mapa);
      mandarQuadro(c);
    }
  }

  return {
    servidor,
    mapa,
    mostrarQuadro,
    mudarBrilho,
    estatisticas,
    /** Escuta e devolve o endereço base (http://host:porta). */
    escutar(porta = 5000, host = '0.0.0.0') {
      return new Promise((resolve, reject) => {
        servidor.once('error', reject);
        servidor.listen(porta, host, () => {
          const { port } = servidor.address();
          resolve(`http://${host === '0.0.0.0' ? '127.0.0.1' : host}:${port}`);
        });
      });
    },
    /** Derruba todas as conexões do fluxo (simula queda). */
    derrubarTodas() {
      for (const c of [...conexoes]) {
        clearTimeout(c.batimento);
        clearTimeout(c.fim);
        conexoes.delete(c);
        c.res.socket?.destroy();
      }
    },
    /** Mostra um passo do cenário em todas as conexões. */
    mostrarPasso(n) {
      passo = n;
      for (const c of conexoes) mandarQuadro(c);
    },
    /** Para de mandar qualquer coisa (nem batimento): para testar o cão de guarda. */
    silenciar() {
      if (avancar) clearInterval(avancar);
      for (const c of conexoes) clearTimeout(c.batimento);
      batimentoMs = 0;
    },
    fechar() {
      if (avancar) clearInterval(avancar);
      for (const c of [...conexoes]) encerrar(c);
      return new Promise((resolve) => {
        servidor.closeAllConnections?.();
        servidor.close(() => resolve());
      });
    },
  };
}
