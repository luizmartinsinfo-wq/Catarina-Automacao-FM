# CATARINA AUTOMAÇÃO FM — PLAYLIST V2
## Arquitetura interna; layout e estética CONGELADOS
Data: 12/11/2026 | Status: especificação para implementação e validação; **não está concluída nem pronta para AR**.

### Decisão irreversível neste trabalho: preservar a interface
- NÃO mudar cores, fontes, cartões, colunas, dimensões, painéis, posição de botões, controles de áudio, VU, atalhos visíveis nem fluxo de navegação do Estúdio.
- Manter WPF e os modelos de apresentação existentes. Adaptadores de dados/bindings podem mudar por dentro, sem alteração visual.
- NÃO migrar a interface para outro software nem reescrever o motor de áudio nesta fase.
- Não gerar EXE sem autorização explícita do operador. Testes devem ocorrer fora do AR.

### Pesquisa de referência
1. **LibreTime** — separação entre "Create the schedule" e "Play the schedule"; a execução não deve depender da edição, com protocolo explícito entre ambos.
   https://libretime.org/docs/stable-3.x/contributor-manual/design/architecture/
2. **PlayIt Live** — playout log como ordem de reprodução única; preenchimento adiantado por agendador; diferentes tipos de itens (áudio, anúncios, marcador de horário, nota de intervalo). Exclusão diferente para item em execução.
   https://docs.playitsoftware.com/PlayItLive/218/en-US/PlayItLive.html
3. **Rivendell** — separar horário agendado do início estimado por durações; log editado e log reproduzido; distinção entre eventos rígidos e relativos.
   https://opsguide.rivendellaudio.org/html/sect.rdlogedit.time_and_time_types.html

As referências são padrões de projeto, não licença para copiar código nem substituir a interface.

### Problemas observados e hipóteses a testar
- _preparedKeys é histórico de preparação, mas foi utilizado como prova de que um bloco ainda está na fila: bloqueia edições futuras legítimas.
- UI virtualizada conserva cartões ou PlannedItem com versão antiga após exclusões/movimentações, enquanto o diário do operador já mudou.
- Atualizações assíncronas de GRADE/MAPA podem chegar fora de ordem; mensagens "Bloco atualizado por outra edição" e cartões ressuscitados.
- PAUSA em área sem destino inequívoco pode ficar órfã, ou a fila restaurada preservar uma pausa removida somente na projeção.
- Bloco sem códigos tem de ser pulado; não é sinônimo de PAUSA nem deve provocar silêncio no AR.
- Uma posição ou código isolado não é identidade confiável (existem códigos repetidos e posições mudam após exclusão).
Esses pontos são hipóteses fundamentadas no código e nos vídeos; nenhum deles deve ser dado como resolvido só pela compilação.

### Contrato da arquitetura V2
**Fontes**: GRADE e MAPA TXT imutáveis no Estúdio, lidos e normalizados.
**Estado canônico**: SequenceStore com IDs estáveis por ocorrência e revisão monotônica. Uma única fonte de verdade para a sequência operacional.
**Diário de comandos**: Insert, Delete, MoveBefore/After, InsertPause, DeletePause, ClearBlock, ResetBlock; cada comando tem ID único e aplicação atômica; salvar em disco antes de publicar nova revisão. Criação de snapshot é derivada, nunca sobrescreve o diário.
**Projeção de UI**: somente leitura; a WPF recebe (revision, rows) e ignora snapshots atrasados. A chave do cartão corresponde ao ID persistente do item, NÃO ao índice da linha.
**Janela de execução**: apenas itens de um horizonte curto e explícito passam do sequenciador para a fila executável. "Preparado" e "Na fila" não são a mesma coisa.
**Reprodutor**: o motor atual recebe somente comandos válidos para itens realmente enfileirados. Operações na projeção futura não param ou reconstroem o AR.
**Histórico**: separado do planejado; músicas já tocadas não voltam porque mudou a projeção.
**Relógio**: hora nominal do TXT separada do ETA operacional por tempo restante e duração; MAPA antes de GRADE em horários iguais; horário rígido nunca é executado indevidamente depois da tolerância.
**PAUSA**: comando explícito com ID próprio; estado pending/active/consumed/removido; nunca implícita em bloco vazio; excluir pausa futura remove seu evento no armazenamento e, se presente, sua entrada pendente na fila.
**Observabilidade**: registrar data, blockId, eventId, revision, editorCommand, filaReal, currentOnAir, sourceHash, projectionHash e motivo de rejeição; permitir exportar diagnóstico sem afetar reprodução.

### Regras de consistência obrigatórias
1. Após salvar um comando válido, qualquer leitura da mesma revisão vê o resultado; não existe segunda sequência mutável controlada por cartão.
2. Exclusão de ID X é idempotente: X não reaparece após Insert/Move/Scroll/Restart/Refresh.
3. Operações com revisão obsoleta não alteram item errado; tentam resolver pelo ID estável, senão retornam conflito com log detalhado e leitura atualizada.
4. Nenhuma operação em bloco futuro muda a música que já está tocando.
5. Blocos vazios consecutivos não impedem avançar ao próximo áudio; PAUSA explícita é respeitada e removível.
6. Não alterar ordem cronológica MAPA→GRADE para mesma hora e preservar regras para horários rígidos.
7. Reabrir o aplicativo e limpar cache não modifica o estado canônico nem cria PAUSA/áudio.
8. Rolagem, virtualização e seleção da WPF são funções de apresentação; não são dados autoritativos de programa.

### Migração sem alterar o visual
**Etapa A — Inventário/auditoria**: mapear cada alteração de _preparedKeys, _operatorJournal, _mainAllRows, _operationalBrowseRows e fila. Reproduzir exatamente os casos dos vídeos e capturar logs atuais. Backup da persistência.
**Etapa B — Núcleo isolado**: construir SequenceStore e CommandProcessor sem WPF nem saída de áudio, com adaptador que leia os TXT e importe com segurança o diário grade-operador-v28.json. Transações persistidas.
**Etapa C — Compatibilidade visual**: adaptar o DataGrid atual para ler snapshots imutáveis; nenhum redesenho de XAML. Garantir que visual e seleção correspondam ao item e revisão.
**Etapa D — Integração segura**: implementar um alimentador de horizonte curto, sem remontar a fila em reprodução. Rodar o novo núcleo em modo shadow (sem transmitir) e comparar com o comportamento do motor atual.
**Etapa E — Testes de estação**: teste de 24–48h com playlist real **fora do AR**. Somente após confirmação do operador propor EXE de teste.
Rollback: manter cópia íntegra de configuração, TXT e diário antes de migração; nenhum reset silencioso.

### Teste de sessão longa (não substituir por smoke isolado)
- Rodar 24–48h simuladas, com alternância MAPA/GRADE, virada de data e sequência contínua.
- Executar pelo menos 1000 operações determinísticas com sementes fixas: excluir, adicionar, mover, repetir códigos, apagar blocos inteiros, adicionar/remover PAUSA, scroll e alternar calendário.
- A cada operação comparar Store, projeção visual, fila real e histórico; registrar primeiro ID e revisão divergentes.
- Injetar leituras TXT e carregamentos de catálogo atrasados ou concluídos fora de ordem.
- Reabrir/restaurar após operações aleatórias e comparar estados; testar queda entre gravação e atualização visual.
- Conferir que a música em execução nunca muda durante edição futura.
- Critérios de aprovação: zero áudio ressuscitado, zero PAUSA órfã, zero exclusão do item errado, zero bloqueio indevido de edição futura, nenhum silêncio introduzido por bloco vazio, nenhum desvio de regra de horário rígido. **Compilar não é suficiente.**

### Limites desta especificação
Documento de arquitetura, não prova de implementação. A versão 8.5.6 tem correções e testes anteriores, mas NÃO corresponde a esta reestruturação e NÃO valida aptidão para entrar no AR.
