// O simulador contra o servidor falso, de verdade (HTTP em 127.0.0.1, porta sorteada).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { once } from 'node:events';
import { Aparelho, parear } from '../lib/aparelho.mjs';
import { criarServidorFalso } from '../lib/servidor.mjs';

async function comServidor(opcoes, corpo) {
  const falso = criarServidorFalso({ quadroMs: 0, ...opcoes });
  const api = await falso.escutar(0, '127.0.0.1');
  try {
    await corpo(falso, api);
  } finally {
    await falso.fechar();
  }
}

const esperarAte = async (cond, ms = 3000) => {
  const fim = Date.now() + ms;
  while (!cond()) {
    if (Date.now() > fim) throw new Error('tempo esgotado');
    await new Promise((r) => setTimeout(r, 10));
  }
};

test('pareamento: código errado mostra o detail; certo, com ou sem hífen e em minúsculas, dá o token', async () => {
  await comServidor({}, async (falso, api) => {
    const errado = await parear({ api, codigo: 'ZZZZ-9999' });
    assert.equal(errado.ok, false);
    assert.equal(errado.status, 400);
    assert.match(errado.mensagem, /errado ou vencido/);
    const certo = await parear({ api, codigo: 'abcd2345' });
    assert.equal(certo.ok, true);
    assert.equal(certo.token, 'token-falso-de-teste');
    assert.equal(certo.dsModulo, 'C1 / módulo 1');
    assert.equal(falso.estatisticas.ultimoPareamento.nrVersao, 100);
    assert.equal(falso.estatisticas.ultimoPareamento.dsVersao, '0.1.0');
  });
});

test('pareamento: tentativas demais dão 429', async () => {
  await comServidor({}, async (_falso, api) => {
    for (let i = 0; i < 10; i++) await parear({ api, codigo: 'XXXX-0000' });
    const r = await parear({ api, codigo: 'ABCD-2345' });
    assert.equal(r.status, 429);
  });
});

test('o fluxo: headers do aparelho, mapa primeiro, quadro em seguida, e o quadro substitui o anterior', async () => {
  await comServidor({}, async (falso, api) => {
    const ap = new Aparelho({ api, token: 'token-falso-de-teste' });
    const tipos = [];
    ap.on('evento', (t) => tipos.push(t));
    const rodando = ap.rodar();
    await esperarAte(() => ap.quadro !== null);
    assert.deepEqual(tipos.slice(0, 2), ['mapa', 'quadro']);
    assert.deepEqual(falso.estatisticas.headers[0], { token: 'token-falso-de-teste', versao: '0.1.0', accept: 'text/event-stream' });
    assert.equal(ap.estado, 'conectado');
    assert.ok(ap.podeAcender());
    // Conectou: a fita de cima pisca verde por 1 s, e depois apaga.
    assert.equal(ap.sinal(ap.conectouEm), 'conectou');
    assert.equal(ap.sinal(ap.conectouEm + 999), 'conectou');
    assert.equal(ap.sinal(ap.conectouEm + 1000), 'apagado');
    assert.equal(ap.mapa.nichos.size, 24);
    assert.equal(ap.quadro.acesos.length, 0);
    falso.mostrarPasso(5); // D6 retido nos dois lados, B3 e B5 completos
    await esperarAte(() => ap.quadro.seq === 2);
    assert.equal(ap.quadro.acesos.length, 4);
    falso.mostrarPasso(1);
    await esperarAte(() => ap.quadro.seq === 3);
    assert.deepEqual(ap.quadro.acesos.map((a) => a.nicho), ['A2']);
    ap.parar();
    assert.equal(await rodando, 'parado');
  });
});

test('token recusado (401): volta ao modo de configuração', async () => {
  await comServidor({}, async (_falso, api) => {
    const ap = new Aparelho({ api, token: 'outro' });
    assert.equal(await ap.rodar(), 'token-recusado');
    assert.equal(ap.estado, 'configuracao');
  });
});

test('fluxo desligado (404): espera a de 404 e tenta de novo', async () => {
  await comServidor({ desligado: true }, async (falso, api) => {
    const ap = new Aparelho({ api, token: 'token-falso-de-teste', espera404Ms: 20 });
    const esperas = [];
    ap.on('queda', (_m, ms) => esperas.push(ms));
    const rodando = ap.rodar();
    await esperarAte(() => esperas.length >= 3);
    assert.deepEqual(esperas.slice(0, 3), [20, 20, 20]);
    assert.ok(falso.estatisticas.headers.length >= 3);
    ap.parar();
    await rodando;
  });
});

test('a API encerra o fluxo: sem carência, o aparelho apaga, respeita o retry: e reconecta recebendo tudo de novo', async () => {
  await comServidor({ duracaoMaxMs: 150, retryMs: 30 }, async (falso, api) => {
    const ap = new Aparelho({ api, token: 'token-falso-de-teste', carenciaMs: 0, sorteio: () => 0 });
    const quedas = [];
    let mapaNaQueda = 'nao-houve';
    ap.on('queda', (motivo, ms) => {
      quedas.push([motivo, ms]);
      mapaNaQueda = ap.mapa;
    });
    const rodando = ap.rodar();
    await esperarAte(() => falso.estatisticas.conexoes >= 3);
    await esperarAte(() => ap.quadro !== null);
    assert.equal(mapaNaQueda, null); // na queda, nada fica aceso
    assert.equal(quedas[0][0], 'a API fechou o fluxo');
    assert.equal(quedas[0][1], 30); // o retry: do fluxo é a base da espera
    ap.parar();
    await rodando;
  });
});

test('a API encerra o fluxo: na carência, o último quadro segue aceso até o mapa da conexão nova', async () => {
  await comServidor({ duracaoMaxMs: 150, retryMs: 30 }, async (falso, api) => {
    const ap = new Aparelho({ api, token: 'token-falso-de-teste', sorteio: () => 0 });
    const naQueda = [];
    ap.on('queda', () => naQueda.push([ap.podeAcender(), ap.sinal(), ap.quadro !== null]));
    const rodando = ap.rodar();
    await esperarAte(() => falso.estatisticas.conexoes >= 3);
    await esperarAte(() => ap.quadro !== null);
    assert.deepEqual(naQueda[0], [true, 'apagado', true]); // aceso, sem o âmbar
    assert.equal(ap.conectouEm, null); // a reconexão na carência não pisca
    ap.parar();
    await rodando;
  });
});

test('a carência acaba: sem reconectar no prazo, apaga', async () => {
  const ap = new Aparelho({ api: 'http://127.0.0.1:9', token: 't', carenciaMs: 1000 });
  ap.estado = 'conectado';
  ap.mapaDaConexao = true;
  ap.mapa = { nichos: new Map(), saidas: [] };
  ap.ultimoEvento = { tipo: 'batimento', em: Date.now() };
  ap.queda('a API fechou o fluxo');
  assert.equal(ap.podeAcender(), true);
  assert.equal(ap.podeAcender(Date.now() + 1000), false);
  assert.notEqual(ap.sinal(Date.now() + 1000), 'apagado');
  // Não passa dos 70 s desde o último evento
  ap.ultimoEvento = { tipo: 'batimento', em: Date.now() - 70_000 };
  ap.estado = 'conectado';
  ap.mapaDaConexao = true;
  ap.carenciaAte = 0;
  ap.queda('queda');
  assert.equal(ap.podeAcender(), false);
  assert.equal(ap.mapa, null);
});

test('sem evento no prazo (o cão de guarda): apaga, fica sem notícia e reconecta', async () => {
  await comServidor({ batimentoMs: 0, retryMs: 20 }, async (falso, api) => {
    const ap = new Aparelho({ api, token: 'token-falso-de-teste', semNoticiaMs: 200, sorteio: () => 0 });
    const rodando = ap.rodar();
    await esperarAte(() => ap.quadro !== null);
    const [motivo] = await once(ap, 'queda');
    assert.match(motivo, /sem evento/);
    assert.equal(ap.estado, 'sem-noticia');
    assert.equal(ap.mapa, null);
    assert.equal(ap.podeAcender(), false);
    await esperarAte(() => falso.estatisticas.conexoes >= 2);
    ap.parar();
    await rodando;
  });
});

test('o batimento conta como notícia', async () => {
  await comServidor({ batimentoMs: 50 }, async (falso, api) => {
    const ap = new Aparelho({ api, token: 'token-falso-de-teste', semNoticiaMs: 250 });
    let quedas = 0;
    ap.on('queda', () => quedas++);
    const batimentos = [];
    ap.on('evento', (t) => t === 'batimento' && batimentos.push(t));
    const rodando = ap.rodar();
    await new Promise((r) => setTimeout(r, 700));
    assert.equal(quedas, 0);
    assert.ok(batimentos.length >= 5);
    ap.parar();
    await rodando;
  });
});

test('colmeia só com a frente: o que é de trás vem para a frente', async () => {
  await comServidor({ soFrente: true }, async (falso, api) => {
    const ap = new Aparelho({ api, token: 'token-falso-de-teste' });
    const rodando = ap.rodar();
    await esperarAte(() => ap.quadro !== null);
    falso.mostrarPasso(2); // B4 ponha aqui; A2 completo (de trás)
    await esperarAte(() => ap.quadro.seq === 2);
    assert.deepEqual(ap.quadro.acesos.map((a) => `${a.nicho}${a.lado}`), ['B4F', 'A2F']);
    assert.equal(ap.quadro.ignorados, 0);
    ap.parar();
    await rodando;
  });
});

test('bancada: o quadro escolhido à mão vai para o aparelho e segura o cenário; o brilho manda o mapa de novo', async () => {
  await comServidor({ soFrente: true }, async (falso, api) => {
    const ap = new Aparelho({ api, token: 'token-falso-de-teste' });
    const tipos = [];
    ap.on('evento', (t) => tipos.push(t));
    const rodando = ap.rodar();
    await esperarAte(() => ap.quadro !== null);

    const pagina = await fetch(`${api}/bancada`);
    assert.equal(pagina.status, 200);
    assert.match(await pagina.text(), /Bancada da luz/);
    const { mapa } = await (await fetch(`${api}/bancada/mapa`)).json();
    assert.equal(mapa.nichos.length, 24);

    const enviar = (caminho, corpo) =>
      fetch(`${api}${caminho}`, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(corpo) });
    const r = await enviar('/bancada/quadro', { acesos: [{ n: 'C3', l: 'T', t: 'B', c: '00C853', r: 'F' }] });
    assert.deepEqual(await r.json(), { conexoes: 1 });
    await esperarAte(() => ap.quadro.seq === 2);
    assert.deepEqual(ap.quadro.acesos.map((a) => `${a.nicho}${a.lado}`), ['C3F']); // só frente: T vai para F
    falso.mostrarPasso(2); // o cenário não passa por cima do quadro à mão
    await esperarAte(() => ap.quadro.seq === 3);
    assert.deepEqual(ap.quadro.acesos.map((a) => a.nicho), ['C3']);

    assert.equal((await enviar('/bancada/quadro', { acesos: 'nada' })).status, 400);
    assert.equal((await enviar('/bancada/brilho', { brilho: 0 })).status, 400);
    const antes = tipos.filter((t) => t === 'mapa').length;
    assert.equal((await enviar('/bancada/brilho', { brilho: 90 })).status, 200);
    await esperarAte(() => tipos.filter((t) => t === 'mapa').length === antes + 1 && ap.quadro?.seq === 4);
    assert.equal(falso.mapa.limites.brilho, 90);

    assert.equal((await enviar('/bancada/cenario', {})).status, 200);
    await esperarAte(() => ap.quadro.seq === 5);
    assert.deepEqual(ap.quadro.acesos.map((a) => a.nicho), ['B4', 'A2']);
    ap.parar();
    await rodando;
  });
});

test('versão abaixo da mínima: não acende e pede a atualização', async () => {
  const versao = { atual: 102, minima: 101, url: '/colmeia-luz.bin', sha256: '0'.repeat(64) };
  await comServidor({ versao }, async (_falso, api) => {
    const ap = new Aparelho({ api, token: 'token-falso-de-teste' });
    const pedidos = [];
    ap.on('atualizar', (regra) => pedidos.push(regra));
    const rodando = ap.rodar();
    await esperarAte(() => ap.quadro !== null);
    assert.deepEqual(pedidos, ['ja']);
    assert.equal(ap.podeAcender(), false);
    assert.equal(ap.sinal(), 'atualizando');
    ap.parar();
    await rodando;
  });
});
