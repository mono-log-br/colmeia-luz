// As regras da conexão do protocolo, como as do firmware (luz_conexao.c, luz_atualizacao.c, luz_versao.c).

export const SEM_NOTICIA_MS = 70_000;
// A carência da reconexão: o fluxo que cai saudável mantém o último quadro até isso, nunca além dos 70 s
export const CARENCIA_MS = 10_000;
export const CONECTOU_MS = 1000; // a fita de cima pisca verde por este tempo quando conecta (LUZ_CONECTOU_MS)
export const ESPERA_404_MS = 60_000;
export const ESPERA_BASE_MS = 1000;
export const ESPERA_MAX_MS = 30_000;

/** "0.1.0" -> 100 (maior*10000 + menor*100 + correção); -1 se não for versão. */
export function versaoCodigo(texto) {
  const m = /^v?(\d+)\.(\d+)\.(\d+)(?:[-+].*)?$/.exec(String(texto ?? ''));
  if (!m) return -1;
  const [maior, menor, correcao] = m.slice(1).map(Number);
  if (menor > 99 || correcao > 99) return -1;
  return maior * 10000 + menor * 100 + correcao;
}

/**
 * A espera da tentativa número "tentativas" (0 = a primeira): 1, 2, 4, 8, 16, 30 s (ou a partir do retry: do
 * fluxo), mais um sorteio de até 20%. sorteio: número em [0, 1).
 */
export function espera(tentativas, retryMs = 0, sorteio = Math.random()) {
  const base = retryMs > 0 ? retryMs : ESPERA_BASE_MS;
  const teto = Math.max(retryMs, ESPERA_MAX_MS);
  const ms = Math.min(base * 2 ** Math.min(tentativas, 30), teto);
  return Math.floor(ms + ms * 0.2 * sorteio);
}

/** 'nada' | 'ja' (abaixo da mínima) | 'quando-vazio' (abaixo da atual). */
export function regraAtualizacao(versaoPropria, publicada) {
  if (!publicada || !publicada.url) return 'nada';
  if (versaoPropria < publicada.minima) return 'ja';
  if (versaoPropria < publicada.atual) return 'quando-vazio';
  return 'nada';
}
