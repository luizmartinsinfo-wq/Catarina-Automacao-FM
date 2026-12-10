# REV6.13.1 — Segurança das saídas de áudio
Base: REV6.13.0 (otimizações), incluindo recuperação GRADE/MAPA da REV6.12.7.

- Seleção manual de AR durante execução, pausa, pre-carga, streaming, leitura, hora certa ou botão no AR é recusada sem chamar mixSessionFailed, stop ou setDevice. A seleção aceita é restaurada.
- Atualização de dispositivos não reaplica a placa oficial válida. A seleção oficial é mantida separada da interface.
- Na perda detectada da placa oficial, a programação é parada pela rotina existente e fica bloqueada até escolha explícita de placa conectada. Não há troca automática de AR nem retomada automática. Não é transferência sem interrupção.
- Pré-escuta, botoneira e auxiliares mantêm suas funções. Evitam reaplicar estados iguais; botões destinados ao AR sem dispositivo ficam bloqueados.
- Ocorrências: PLACA_AR_TROCA_BLOQUEADA, PLACA_AR_DESCONECTADA, PLACA_AR_SELECIONADA.
- Nenhuma mudança no motor de mixagem, resolvedor das vinhetas ou regra de programação.

## Teste obrigatório isolado no Windows
1. Backup. Compile com GERAR_EXE_WINDOWS.bat. Confira a versão REV6.13.1 e isole o transmissor.
2. Toque uma sequência musical. Durante a música e durante uma sobreposição tente selecionar outra placa AR. Deve retornar à placa anterior, avisar BLOQUEADO e continuar tocando. Repita com pausa, streaming, TTS e leitura.
3. Mude a pré-escuta, botões e auxiliares com a playlist tocando. Verifique som e estabilidade, usando placas diferentes do transmissor.
4. Conecte USB/Bluetooth não usados no AR; não deve trocar AR. Desconecte apenas a placa oficial em teste isolado: deve parar com aviso, sem escolher outra placa. Reconecte, selecione explicitamente uma placa e pressione PLAY.
5. Com STOP, mude AR normalmente. Confira GRADE e MAPA e seus marcadores.

A causa exata do reinício do processo não foi confirmada. A política e regressões C++ passaram; a integração Qt, driver, hotplug real e ausência de reinício não foram testados neste ambiente. A confirmação de placa após perda é mantida durante o processo atual; não altera as regras de inicialização/supervisor anteriores. Não usar no ar antes dos testes.
