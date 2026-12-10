# REV6.13.2 — Monitor interno de desempenho

Base integral: REV6.13.1. Nao altera motor de audio, politica de saidas AR, arquivos de cadastro, formato GRADE/MAPA, TTS, mixagem ou vinhetas. Vinhetas pontes continuam fora deste escopo.

1. Backup dos ajustes e da versao anterior. Extraia em pasta nova e execute `GERAR_EXE_WINDOWS.bat` (MSYS2/Qt ja instalados).
2. Teste inicialmente fora do ar. Abra Configuracoes > Diagnostico > MONITOR DE DESEMPENHO. O painel nao modal pode ficar aberto durante a edicao da playlist. CPU/RAM do processo sao consultadas a cada 2 s apenas enquanto visivel, no Windows. CPU e percentual normalizado pela capacidade logica total; RAM e working set, nao memoria privada. Primeira amostra CPU indisponivel.
3. Experimente excluir, inserir e arrastar itens; confira tambem sincronizacao TXT, TTS e previsao. Use COPIAR DIAGNOSTICO e envie o texto, preferencialmente antes de fechar/reiniciar o aplicativo.
4. Tempos em ms: ultimo, media acumulada, maximo, contagem e lentas (>=250 ms). Os escopos medem tempo decorrido de rotinas da interface, inclusive chamadas aninhadas (nao somar). Sincronizacao forcada/manual de TTS e locucoes excluida das respectivas medicoes para evitar contar espera por dialogs. Verificacao FIXO e atualizacao do estudio medidas sem alterar os intervalos. Heartbeat de 1 s mede atraso aproximado de entrega de eventos Qt, nao latencia do som ou garantia de transmissao. Suspensao do PC tambem pode produzir atraso elevado.
5. Armazena apenas 32 eventos lentos em buffer circular, contadores cumulativos e tempos. Nao grava novo log em disco nem envia dados. Reiniciar limpa o monitor; logs operacionais PERF_GRADE/PERF_PREVISAO anteriores continuam existentes. Nao representa monitoramento de audio nem watchdog novo.

Validacao: 6 testes selecionados no nucleo sem Qt. Compilacao da interface, APIs Windows e desempenho real ainda pendentes. Nao foi gerado EXE neste ambiente. Ver RESULTADO_TESTES_REV6_13_2.txt.
