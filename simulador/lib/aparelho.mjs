// O aparelho em software: pareia, abre o fluxo como o firmware (mesmos headers, espera exponencial com sorteio,
// retry:, 401, 404, cão de guarda de 70 s) e guarda o mapa e o quadro para desenhar.

import { EventEmitter } from 'node:events';
import { LeitorSse } from './sse.mjs';
import { lerMapa, lerQuadro } from './mapa.mjs';
import { ESPERA_404_MS, SEM_NOTICIA_MS, espera, regraAtualizacao, versaoCodigo, CARENCIA_MS, CONECTOU_MS } from './conexao.mjs';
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
  constructor({ api, token, versao = VERSAO, semNoticiaMs = SEM_NOTICIA_MS, carenciaMs = CARENCIA_MS, espera404Ms = ESPERA_404_MS, sorteio = Math.random } = {}) {
    super();
    this.api = api;
    this.token = token;
    this.versao = versao;
    this.semNoticiaMs = semNoticiaMs;
    this.carenciaMs = carenciaMs;
    this.carenciaAte = 0; // depois da queda, o último quadro vale até aqui
    this.mapaDaConexao = false;
    this.conectouEm = null; // quando chegou o mapa depois de um conectando à vista: a fita de cima pisca verde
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

  /** Na carência da reconexão: o último mapa e quadro continuam acesos. */
  emCarencia(agora = Date.now()) {
    return this.mapa !== null && agora < this.carenciaAte;
  }

  /** Só acende com o fluxo conectado e o mapa desta conexão (ou na carência), e nunca abaixo da versão mínima. */
  podeAcender(agora = Date.now()) {
    if (this.regra === 'ja') return false;
    return (this.estado === 'conectado' && this.mapaDaConexao && this.mapa !== null) || this.emCarencia(agora);
  }

  sinal(agora = Date.now()) {
    if (this.estado === 'configuracao') return SINAL.CONFIGURACAO;
    if (this.emCarencia(agora)) return SINAL.APAGADO;
    if (this.regra === 'ja') return SINAL.ATUALIZANDO;
    if (this.estado === 'conectado') {
      const desde = this.mapaDaConexao && this.conectouEm !== null ? agora - this.conectouEm : -1;
      return desde >= 0 && desde < CONECTOU_MS ? SINAL.CONECTOU : SINAL.APAGADO;
    }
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
        // Fora da carência (a reconexão de sempre, que não aparece), é a hora em que conectou.
        this.conectouEm = this.emCarencia(this.ultimoEvento.em) ? null : this.ultimoEvento.em;
        this.mapa = lerMapa(dados);
        this.mapaDaConexao = true;
        this.carenciaAte = 0; // o mapa novo substitui o que a carência segurava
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
      this.carenciaAte = 0;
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
    this.mapaDaConexao = false;
    if (!this.emCarencia()) {
      this.mapa = null;
      this.quadro = null;
      this.regra = 'nada';
    }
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
    // O fluxo que cai saudável (a API o encerra de tempos em tempos) segura o último quadro na carência, nunca além dos
    // 70 s desde o último evento. Fora dela, luz velha é pior que luz apagada: esquece tudo até o próximo mapa.
    const agora = Date.now();
    if (this.estado === 'conectado' && this.mapaDaConexao && this.mapa !== null && this.ultimoEvento) {
      const ate = Math.min(agora + this.carenciaMs, this.ultimoEvento.em + this.semNoticiaMs);
      this.carenciaAte = ate > agora ? ate : 0;
    } else if (!this.emCarencia(agora)) {
      this.carenciaAte = 0;
    }
    this.mapaDaConexao = false;
    if (!this.emCarencia(agora)) {
      this.mapa = null;
      this.quadro = null;
    }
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
