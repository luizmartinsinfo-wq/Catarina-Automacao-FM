# REV6.14.9C — ganho direto com controle local de picos
Base: 9B, sem alteração no streaming, GRADE/MAPA, proteção de fala ou mixagem.

- Ganho de -60 a +60 dB em ponto flutuante, depois da normalização (quando selecionada). A referência de LUFS agora é a base, não o teto do ganho manual. Em Somente aumentar, a etapa automática pode ser ignorada, mas o ganho manual explícito permanece. Isso muda a interpretação dos ajustes antigos de normalização + ganho: revise-os fora do AR.
- Ganho positivo: saturação suave com sobreamostragem 4x, seguida de limitador rápido (1 ms de ataque e 5 ms de recuperação, teto de amostra -0,3 dBFS). Não é garantia de true peak ou ausência de distorção. Ganhos muito altos saturam de propósito e podem elevar ruído. O compressor anterior continua opcional.
- Original e herança continuam disponíveis. Para aplicar por pasta, escolha Ganho direto, ajuste o ganho e marque a prioridade da pasta. Original individual explícito continua prevalecendo.
- AGORA mostra FX ORIGINAL ou PROCESSADO conforme o caminho realmente selecionado no player, com ganho solicitado e LUFS do cache quando a medição existe. VU existente mede PCM e volume Qt, não a placa de saída física. Não é medição da mixagem física final.
- Nova assinatura de cache evita reutilizar tratamento anterior. Enquanto o cache novo não estiver pronto, a reprodução original continua; nenhum áudio já iniciado é trocado. Confira status e pré-escuta antes do AR. Limpeza de cache continua na inicialização.

## Teste recomendado
1. Fora do AR, escolha um arquivo de notícia ou o arquivo baixado da Voz do Brasil, selecione Ganho direto e comece em +12 dB. Desative o compressor para isolar o teste de ganho. Salve, processe, espere PRONTO e compare original/processado na pré-escuta com o mesmo volume de saída. Aumente aos poucos.
2. Repita com uma pasta de dois arquivos, com prioridade da pasta. Confirme o status de cada um.
3. Insira o arquivo já pronto na GRADE de teste. Confira FX PROCESSADO no AGORA, e VU. Se ORIGINAL, não considere aprovado.
4. Preserve a 9B como reserva; compile pelo GERAR_EXE_WINDOWS.bat. FFmpeg precisa conter o filtro asoftclip (ffmpeg -filters).

Validação: TESTE_FORCA_REV6_14_9C.py executado com FFmpeg Linux, 14 casos sintéticos MP3/WAV. Também teste offline de trecho da captura de tela fornecida, não do MP3 original. Sem Qt/Windows neste ambiente, sem EXE e sem homologação do AR. A saída digital tem limite físico; ganho arbitrário não equivale a aumento ilimitado de volume audível.
