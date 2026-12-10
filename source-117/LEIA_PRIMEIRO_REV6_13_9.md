# REV6.13.9 — Salvamento e desempenho (etapa 1)
Base: REV6.13.8. Sem vinhetas pontes automáticas.

- A geração oficial e seu manifesto continuam sendo publicados de forma síncrona e atômica, com as mesmas verificações e rollback anteriores.
- O espelho legado `playlist_operacional.json` é serializado e gravado por um único worker, com no máximo uma fotografia pendente além da gravação em curso. Commits sem mudança de geração não repetem o espelho.
- O worker não toca no áudio, nos widgets ou na timeline. O espelho pode ficar brevemente atrasado; o manifesto é a fonte oficial. Ao iniciar a partir de um manifesto válido, o espelho é reconstruído. Ao encerrar normalmente, a fila é drenada. Backups operacionais explícitos aguardam a fila; o backup automático adia enquanto houver trabalho.
- Falhas do espelho são registradas no log, sem reverter uma geração oficial já publicada. O worker verifica a geração antes de escrever e antes de publicar; não substitui o protocolo de coordenação do manifesto.
- Nenhuma alteração no motor de áudio, onda, regras de sorteios, cabeçalho, meteorologia ou vinhetas.
- O salvamento oficial ainda pode causar pausas. Não há medição de ganho no Windows nesta etapa. Testes de núcleo selecionados: 7/7; teste Qt do espelho adicionado, ainda não executado.

## Testar fora do ar
Compilar com GERAR_EXE_WINDOWS.bat ou CI UCRT64. Faça backup e use uma cópia dos dados operacionais. Alterar itens futuros rapidamente, inclusive GRADE e MAPA; fechar e abrir, conferir ordem, exclusões e cabeçalhos. Conferir Diagnóstico e ocorrencias_v099.log (PERF_GRADE, ESPELHO_LEGADO_FALHA). Não alterar saídas AR durante playback.
