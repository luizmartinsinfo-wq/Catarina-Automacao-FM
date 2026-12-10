# Catarina Automação FM — R21Z18F REV6.9

Base: REV6.8.2, áudio aprovado. Ganho, compressor, processamento WAV e preparação de Hora Certa preservados.

## Teste no Windows
- Extraia em nova pasta, preserve os dados e execute GERAR_EXE_WINDOWS.bat.
- Na Grade, compare AGORA, PRÓXIMO e waveform de um bloco TTS: nome do programa e bloco, voz, modo e situação nos cartões.
- No Estúdio TTS > Programas, selecione um programa salvo e clique TRILHA DO PROGRAMA. Escolha herdar, personalizar ou sem trilha.
- Selecione um bloco salvo e clique TRILHA. O bloco prevalece sobre o programa; o programa prevalece sobre os ajustes gerais.
- Escolha arquivo fixo ou pasta aleatória e ajuste volume (-42 a 0 dB) e ducking (0 a 30 dB de redução). Não é necessário regenerar a voz para trocar a trilha. A configuração vale para a reprodução na Grade.
- Se trilha personalizada estiver indisponível, a voz deve continuar sem trilha. Teste a opção sem trilha mesmo com trilha geral cadastrada.
- As preferências novas são gravadas no QSettings existente e incluídas no backup de ajustes.
- A botoneira apresenta programa, bloco, voz e situação do texto. WAV/duração pertencem a cada ocorrência da Grade.

## Validação
3 testes do núcleo (identidade TTS, validade e ganho) executados com sucesso no ambiente Linux. A interface Qt6 e a reprodução por programa/bloco ainda precisam ser compiladas e testadas no Windows. Nenhum EXE gerado.

## Próxima revisão — REV6.9.1
- Ícone personalizado do executável (.ico multi-resolução), recurso Windows, ícone de janela e barra de tarefas e atalhos.
- Visibilidade dos cartões e painéis, por usuário; permissões; limpeza de testes obsoletos após conferir dependências.
