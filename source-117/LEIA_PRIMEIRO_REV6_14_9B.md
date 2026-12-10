# REV6.14.9B — Propriedades unificadas do áudio

Base: REV6.14.9A. Sem alteração de filtros, limites de ganho, streaming ou arquivos originais.

- Acervo: botão direito no áudio > PROPRIEDADES DO ÁUDIO (VOLUME / TRILHA). Marcadores: botão PROPRIEDADES DO ÁUDIO abre a mesma janela. Status e processamento manual da configuração salva estão nesta janela. Salvar aplica a configuração e solicita processamento.
- Original — desligar ganho e tratamento: ignora normalização, ganho, compressor e mudo individuais e da pasta, inclusive prioridade. Remove ajustes individuais de volume ao salvar. Não altera trilha, carimbos, marcadores, mixagem ou volume geral da saída.
- Remover ajustes individuais / herdar pasta: remove o ganho e tratamento individuais e volta à regra da pasta ao salvar.
- Pasta: DESATIVAR GANHO E TRATAMENTO PARA TODOS seleciona Desativado + prioridade. Salvar torna neutros os ganhos de todos os arquivos abrangidos, inclusive antigos ajustes individuais e mudo. Esses ajustes ficam preservados e podem voltar se a prioridade for removida. Subpastas com configuração própria mantêm suas regras. Original individual prevalece mesmo em uma pasta ativa.
- Mixagem (transições) é separada: não muda volume.
- A mudança é aplicada às próximas reproduções. Decks futuros podem ser refeitos quando houver margem segura; nunca interrompe um deck iniciado.
- Teste Qt de precedência incluído no script Windows. A GUI não foi compilada neste ambiente.
