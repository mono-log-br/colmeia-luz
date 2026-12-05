// O aparelho em software: pareia, abre o fluxo como o firmware (mesmos headers, espera exponencial com sorteio,
// retry:, 401, 404, cão de guarda de 70 s) e guarda o mapa e o quadro para desenhar.

import { EventEmitter } from 'node:events';
import { LeitorSse } from './sse.mjs';
import { lerMapa, lerQuadro } from './mapa.mjs';
import { ESPERA_404_MS, SEM_NOTICIA_MS, espera, regraAtualizacao, versaoCodigo } from './conexao.mjs';
import { SINAL } from './desenho.mjs';

export const VERSAO = '0.1.0';
export const PLACA = 'simulador';

/** O caminho relativo ao endereço base (com o caminho dele, se houver), como o luz_url_juntar do firmware. */
export function juntar(api, caminho) {
  if (/^https?:\/\//.test(caminho)) return caminho;
  return `${api.replace(/\/+$/, '')}${caminho.startsWith('/') ? '' : '/'}${caminho}`;
}

/** POST /api/AparelhoLuz/pareamento. {ok: true, ...resposta} ou {ok: false, status, mensagem}. */
export async function parear({ api, codigo, versao = VERSAO, mac = '02:00:00:00:00:01', placa = PLACA }) {
  let resposta;
  try {
    resposta = await fetch(juntar(api, '/api/AparelhoLuz/pareamento'), {
      method: 'POST',
      headers: { 'Content-Type': 'application/json', Accept: 'application/json' },
      body: JSON.stringify({ dsCodigo: codigo, dsVersao: versao, nrVersao: versaoCodigo(versao), dsMac: mac, dsPlaca: placa }),
    });
  } catch (erro) {
    return { ok: false, status: 0, mensagem: `Não foi possível falar com a API (${erro.cause?.code ?? erro.message}).` };
  }
  const texto = await resposta.text();
  let corpo = null;
  try {
    corpo = JSON.parse(texto);
  } catch {
    // sem JSON
  }
  if (resposta.status === 200 && corpo?.token) return { ok: true, ...corpo };
  const padrao =
    resposta.status === 400
      ? 'Código errado ou vencido.'
      : resposta.status === 429
        ? 'Tentativas demais. Espere alguns minutos.'
        : `A API respondeu ${resposta.status}.`;
  return { ok: false, status: resposta.status, mensagem: corpo?.detail || corpo?.title || padrao };
}

const dormir = (ms, sinal) =>
  new Promise((resolve) => {
    const t = setTimeout(resolve, ms);
    sinal?.addEventListener('abort', () => {
      clearTimeout(t);
      resolve();
    });
  });

/**
 * Eventos: 'estado' (estado), 'evento' (tipo, dados), 'mapa' (mapa), 'quadro' (quadro), 'resposta' (status),
 * 'queda' (motivo, esperaMs), 'token-recusado', 'atualizar' (regra, versao).
 */
export class Aparelho extends EventEmitter {
  constructor({ api, token, versao = VERSAO, semNoticiaMs = SEM_NOTICIA_MS, espera404Ms = ESPERA_404_MS, sorteio = Math.random } = {}) {
    super();
    this.api = api;
    this.token = token;
    this.versao = versao;
    this.semNoticiaMs = semNoticiaMs;
    this.espera404Ms = espera404Ms;
    this.sorteio = sorteio;
    this.estado = 'conectando';
    this.mapa = null;
    this.quadro = null;
    this.ultimoEvento = null; // {tipo, em}
    this.tentativas = 0;
    this.retryMs = 0;
    this.conexoes = 0;
    this.regra = 'nada';
    this.parado = false;
    this.controle = null;
  }

  mudarEstado(estado) {
    if (this.estado !== estado) {
      this.estado = estado;
      this.emit('estado', estado);
    }
  }

  /** Só acende com o fluxo conectado e o mapa desta conexão, e nunca abaixo da versão mínima. */
  podeAcender() {
    return this.estado === 'conectado' && this.mapa !== null && this.regra !== 'ja';
  }

  sinal() {
    if (this.estado === 'configuracao') return SINAL.CONFIGURACAO;
    if (this.regra === 'ja') return SINAL.ATUALIZANDO;
    if (this.estado === 'conectado') return SINAL.APAGADO;
    return SINAL.CONECTANDO;
  }

  parar() {
    this.parado = true;
    this.controle?.abort();
  }

  aoEvento(tipo, dados) {
    this.ultimoEvento = { tipo, em: Date.now() };
    this.tentativas = 0;
    this.mudarEstado('conectado');
    this.emit('evento', tipo, dados);
    try {
      if (tipo === 'mapa') {
        this.mapa = lerMapa(dados);
        this.quadro = null; // o quadro velho é do mapa velho
        this.regra = regraAtualizacao(versaoCodigo(this.versao), this.mapa.versao);
        if (this.regra === 'ja') this.emit('atualizar', this.regra, this.mapa.versao);
        this.emit('mapa', this.mapa);
      } else if (tipo === 'quadro' && this.mapa) {
        this.quadro = lerQuadro(dados, this.mapa);
        if (this.regra === 'quando-vazio' && this.quadro.acesos.length === 0) {
          this.emit('atualizar', this.regra, this.mapa.versao);
        }
        this.emit('quadro', this.quadro);
      }
    } catch (erro) {
      if (tipo === 'quadro') this.quadro = null; // ilegível: apaga
      this.emit('erro', `${tipo} inválido: ${erro.message}`);
    }
  }

  /** Uma conexão: devolve a espera até a próxima, ou null se o token foi recusado. */
  async conectar() {
    this.controle = new AbortController();
    const { signal } = this.controle;
    let resposta;
    try {
      resposta = await fetch(juntar(this.api, '/api/AparelhoLuz/eventos'), {
        headers: {
          Accept: 'text/event-stream',
          'Cache-Control': 'no-cache',
          'X-Aparelho-Token': this.token,
          'X-Aparelho-Versao': this.versao,
        },
        signal,
      });
    } catch (erro) {
      this.emit('resposta', -1);
      return this.queda(`sem conexão (${erro.cause?.code ?? erro.name})`);
    }
    this.emit('resposta', resposta.status);
    if (resposta.status === 401) {
      await resposta.body?.cancel();
      this.mapa = null;
      this.quadro = null;
      this.mudarEstado('configuracao');
      this.emit('token-recusado');
      return null;
    }
    if (resposta.status !== 200) {
      await resposta.body?.cancel();
      const ms = resposta.status === 404 ? this.espera404Ms : espera(this.tentativas++, this.retryMs, this.sorteio());
      if (this.estado !== 'sem-noticia') this.mudarEstado('conectando');
      this.emit('queda', `HTTP ${resposta.status}`, ms);
      return ms;
    }

    this.conexoes++;
    this.mapa = null;
    this.quadro = null;
    this.regra = 'nada';
    let ultimaNoticia = Date.now();
    const leitor = new LeitorSse({
      aoEvento: (tipo, dados) => {
        ultimaNoticia = Date.now();
        this.aoEvento(tipo, dados);
      },
      aoRetry: (ms) => {
        this.retryMs = ms;
      },
    });
    let vencido = false;
    const cao = setInterval(() => {
      if (Date.now() - ultimaNoticia >= this.semNoticiaMs) {
        vencido = true;
        this.controle.abort();
      }
    }, Math.min(1000, Math.max(10, this.semNoticiaMs / 10)));
    let motivo = 'a API fechou o fluxo';
    try {
      const decodificador = new TextDecoder();
      for await (const pedaco of resposta.body) {
        leitor.alimentar(decodificador.decode(pedaco, { stream: true }));
      }
    } catch (erro) {
      motivo = vencido ? `${Math.round(this.semNoticiaMs / 1000)} s sem evento` : `queda (${erro.name})`;
    } finally {
      clearInterval(cao);
    }
    return this.queda(motivo);
  }

  queda(motivo) {
    // Luz velha é pior que luz apagada: esquece tudo até o próximo mapa.
    this.mapa = null;
    this.quadro = null;
    this.mudarEstado(this.estado === 'conectado' ? 'sem-noticia' : this.estado === 'sem-noticia' ? 'sem-noticia' : 'conectando');
    const ms = espera(this.tentativas++, this.retryMs, this.sorteio());
    this.emit('queda', motivo, ms);
    return ms;
  }

  /** Roda até parar() ou o token ser recusado (devolve 'token-recusado' ou 'parado'). */
  async rodar() {
    while (!this.parado) {
      const ms = await this.conectar();
      if (ms === null) return 'token-recusado';
      if (this.parado) break;
      this.controle = new AbortController();
      await dormir(ms, this.controle.signal);
    }
    return 'parado';
  }
}
