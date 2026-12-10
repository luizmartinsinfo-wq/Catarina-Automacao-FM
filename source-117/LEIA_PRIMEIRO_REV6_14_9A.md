# REV6.14.9A — ganho real e prioridade da pasta
Base: REV6.14.9, sem mudança nos módulos de streaming, proteção de fala, TTS ou formato da grade.

## Teste fora do AR
1. Acervo > clique direito na pasta > PROCESSAMENTO AUTOMÁTICO DA PASTA.
2. Escolha Ganho direto (sem normalização), deixe o compressor desmarcado para avaliar apenas ganho, ajuste +12 dB inicialmente. A faixa disponível é -60 a +60 dB. O teto de -8 LUFS só vale para os modos de normalização. O ganho direto positivo passa por um limitador de pico de -0,3 dBFS (amostras; não garante true peak ou soma de canais). Ganhos excessivos podem produzir compressão extrema, ruído e distorção.
3. Marque Aplicar a todos os arquivos (prioridade sobre ajustes individuais de ganho e tratamento). Salve. É necessário salvar a pasta novamente para ativar essa opção em configurações antigas. A pasta explícita mais próxima do arquivo prevalece; subpastas com configuração própria mantêm sua regra. Mudo, trilhas e marcadores são preservados. Ao desmarcar prioridade, os ajustes individuais anteriores voltam a valer.
4. Clique direito em um áudio > STATUS DO TRATAMENTO; o status mostra origem do perfil, ganho, LUFS antes/depois quando medidos, erro/fila/pronto. PROCESSAR ÁUDIO AGORA prioriza o arquivo. Alternativamente, use Marcadores > PROCESSAR AGORA > OUVIR PROCESSADO > PRÉ-ESCUTAR numa saída isolada.
5. Compare dois arquivos da mesma pasta, um com ajuste antigo, outro novo. Depois de PRONTO, verifique GRADE, MAPA e BOTONEIRA. Se precisar alterar individualmente, desmarque prioridade na pasta e use Ganho direto no arquivo (desmarque herdar ganho).

## Fila e cache
Varredura separada do processamento, lotes limitados e varredura retomável; prioridade para itens da programação próxima, arquivo manual e pasta recém-configurada. O processamento continua serial e pode demorar. Se o arquivo tratado ainda não existir, mantém o original; ganho positivo não pode ser aplicado pelo QAudioOutput enquanto pendente. Nenhum áudio que já começou no AR é trocado. Decks futuros são atualizados quando for seguro. Limite de cache/arquivo longo da 9 preservado. Cópias antigas não são removidas durante o AR.

## Validação
8 testes com sinal sintético e 6 com voz sintetizada WAV/MP3, em FFmpeg Linux, preservando os originais. 3 testes selecionados do núcleo C++ da 9 (sem mudança no núcleo). Não houve compilação Qt/Windows, teste real da herança por QSettings, saída de áudio nem homologação de estúdio. Não inclui EXE. Extraia em pasta nova, rode GERAR_EXE_WINDOWS.bat e mantenha a versão anterior como reserva.
