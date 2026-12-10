# REV6.13.0 — Desempenho e estabilidade (etapa 2)

Base: REV6.12.7, aprovada na rádio. A pedido do operador, a próxima revisão prioriza desempenho; VINHETAS PONTES automáticas ficam para uma futura versão.

## Alterações
- Consulta ao item NO AR usa uma posição já validada; se a posição não corresponder ao ID, usa a busca anterior. O cursor é atualizado em partidas, avanços, saltos FIXOS, STOP e commits. Não altera a lógica de proteção, ordem ou revisão operacional.
- Identidade imutável do conteúdo da Timeline independente do cursor; cópias/rollback preservam a identidade e transações distintas recebem nova identidade, mesmo com igual revisão numérica.
- A previsão visual reutiliza os cálculos estáticos de duração útil e encaixe enquanto o conteúdo, marcadores, catálogo, mixer, modo de mixagem e durações sondadas permanecem iguais. O relógio, posição e previsões de Hora Certa continuam dinâmicos. Não modifica o motor de áudio.
- Evita construir a projeção preliminar de Hora Certa quando não há comando/registro válido, e reconstruir a lista de marcos do painel de pontualidade a cada atualização.
- Registro PERF_PREVISAO no log ocorrencias_v099.log, quando uma previsão demora pelo menos 250 ms, limitado a um registro por minuto. Inclui tempo total, base, projeção e painel. Diagnóstico PERF_GRADE anterior preservado.
- Não altera lógica de resolução de vinhetas (inclusive identificador do resolvedor REV6_12_7), catálogo, TTS, streaming, mixagem, saídas de áudio, configuração ou formatos persistidos. Nenhuma rotina automática de vinhetas pontes nesta revisão.

## Validação
86/86 testes de núcleo e demais testes sem Qt passaram em Release Linux; repetição com assert habilitado (-O2 -UNDEBUG) também passou 86/86. Novo teste valida identidade de conteúdo em edições divergentes, rollback, proteção do NO AR e saltos FIXOS. A GUI Qt6, compilação Windows e desempenho real da interface não foram testados neste ambiente. O cache adiciona mapas de duração e encaixe em memória, proporcionais à quantidade de itens; o restante da projeção ainda é recalculado. Não há promessa de ganho percentual no Windows.

## Instalação e teste
1. Backup das configurações e da programação. Extraia em nova pasta e execute GERAR_EXE_WINDOWS.bat.
2. Com a versão anterior fechada, teste fora do ar com a programação atual. Confira GRADE, MAPA, transições, marcadores, Hora Certa, PAUSA/TRILHA, exclusão e movimentação de itens futuros.
3. Se houver lentidão, envie os registros PERF_GRADE e PERF_PREVISAO. Compare a resposta durante alguns minutos de reprodução e, posteriormente, em operação prolongada. Mantenha a REV6.12.7 para retorno caso necessário.

Executável esperado: CatarinaFM_R21Z18F_REV6_13_0_DESEMPENHO.exe. O ZIP contém código-fonte e scripts, não o EXE compilado.
