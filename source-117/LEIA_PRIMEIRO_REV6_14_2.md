# REV6.14.2 — Marcadores e playlist

Base: REV6.14.1. Inclui o comando @REFRAO do TTS.

- Marcadores: reaproveita o ID permanente de um arquivo conhecido pelo caminho, mesmo se o cadastro da pasta tiver sido recriado. Não transfere registros, não muda códigos, não apaga marcas nem modifica o áudio. Um arquivo desconhecido fora das pastas cadastradas continua protegido. Se houver mais de um registro para o mesmo caminho normalizado, requer reconciliação.
- Acervo, botoneira e GRADE/MAPA usam esse mesmo procedimento. Marcadores salvos atualizam a fila futura, mantendo os decks que já começaram. O corte não destrutivo é aplicado na mixagem automática; esta revisão não modifica o modo de reprodução direta sem mixagem.
- Playlist: evita cópias de vetores de identidades musicais desnecessárias, consultas de horários reais para itens irrelevantes e varreduras da programação após identificar que a seleção não é TTS. As regras musicais e o salvamento oficial síncrono permanecem. Inserção de áudio já cadastrado em categoria geral preserva a classificação não musical.
- Diagnóstico: PERF_GRADE registra salvamentos e atualizações visuais manuais a partir de 40 ms, separando preparação, verificação, escrita e atualização visual. Não foram feitas medições de desempenho do Qt/Windows.

Compilar pelo GERAR_EXE_WINDOWS.bat. Executável identificado: CatarinaFM_R21Z18F_REV6_14_2_MARCADORES_PLAYLIST.exe. Manter a versão anterior e testar fora do AR antes de trocar.

Validação Linux C++ sem Qt: 3 testes CTest selecionados aprovados (CadastroManualPastasV08, TtsRefrainRev6141, LocalDeleteRev6141); 72 verificações no teste de cadastro. Compilação Qt/Windows e reprodução real ainda pendentes.
