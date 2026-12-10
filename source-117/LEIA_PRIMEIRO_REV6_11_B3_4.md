# REV6.11 B3.4 — Última execução no rodapé da playlist

Base: REV6.11 B3.3, sem alterar a recuperação da data, Iniciar daqui, meteorologia, ordem ou regras de mixagem.

- Selecionar um áudio na GRADE/MAPA: rodapé discreto, uma linha, data e hora local.
- Mesmo caminho de arquivo (normalizado, sem distinguir maiúsculas no Windows) compartilha o horário entre ocorrências.
- Registro em QSettings local, a partir da primeira confirmação PlayingState do player operacional por execução, inclusive decks de mixagem e transição final da hora certa. Não é prova de áudio audível na saída física.
- Não registra pré-escuta, botoneira, trilha interna de BG, comandos TXT/PAUSA ou trechos internos da hora certa. Áudios TTS com novo caminho têm histórico próprio.
- Retomar pausa ou repetir uma trilha em loop não grava novo horário. Sem registro anterior: informa sem registro (não inventa histórico antigo).
- Gravação adiada para o ciclo seguinte do event loop; nenhuma alteração nos JSONs/TXT da programação.

Validação: revisão estática e conferência do ZIP. Interface Qt6 e áudio real ainda precisam de compilação/teste no Windows. Execute GERAR_EXE_WINDOWS.bat; teste fora do AR, toque um áudio, selecione outra ocorrência do mesmo arquivo, feche e reabra; confirme persistência. Pré-escute um arquivo ainda não tocado e confira que continua sem registro.
