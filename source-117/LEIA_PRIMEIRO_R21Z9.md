# CATARINA AUTOMAÇÃO FM — R21Z9 — HORA CERTA SEM QUEBRAR CONTADORES

## Correção do problema observado na Playlist

A presença de `HORA CERTA (SORTEIO DE VOZ)` e de `HORA CERTA - ...` fazia os próximos horários, inclusive PRÓXIMO BLOCO, ficarem indisponíveis (`--:--:--`).

- O comando Hora Certa NÃO é parada operacional. A previsão deve continuar após ele.
- Inicialmente, quando ainda não há duração aferida, a previsão usa **12 segundos provisórios**, que são sinalizados como estimativa (`≈`). NÃO se trata de tempo garantido.
- Para comandos próximos, o Catarina consulta o pacote de Hora Certa por voz e busca, sem saída de áudio, a duração real dos trechos FR, HORA e MIN por metadados. Estima pela média das vozes disponíveis; a voz definitiva só será escolhida na hora do AR.
- Quando a Hora Certa já está no AR, o horário do próximo item considera o trecho atual e TODOS os trechos restantes da mesma locução.
- PAUSA manual, TRILHA em loop e LEITURA/TXT continuam com as suas regras de barreira, sem inventar tempo de encerramento.
- A previsão não altera a Playlist, o motor de áudio, o RDS ou o conteúdo dos TXT.

## Teste sugerido

Monte, em uma saída isolada, a sequência: música → Hora Certa (sorteio) → música → Hora Certa por voz → música, depois um novo bloco. Confirme que o ETA de cada música e do próximo bloco continua visível (pode ter `≈`). Confira novamente enquanto a Hora Certa estiver efetivamente tocando. Repita com PAUSA após a Hora Certa: nesse caso, a PAUSA deve interromper a previsão após sua entrada.

## Compilação Windows

Extraia o ZIP em uma pasta nova e execute `GERAR_EXE_WINDOWS.bat`. Arquivo esperado: `dist/CatarinaFM_R21Z9_HORA_CERTA_ETA.exe` após compilação bem-sucedida. Nunca substitua a automação em transmissão oficial sem primeiro testar o AR isolado.

Testes de núcleo compilados no Linux; a interface Qt6 requer validação no Windows.
