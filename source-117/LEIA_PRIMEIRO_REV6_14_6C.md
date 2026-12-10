# CATARINA AUTOMAÇÃO FM — REV6.14.6C (fonte experimental)

Base REV6.14.6B. Não gera EXE neste ambiente. Não modifica GRADE/MAPA, arquivos originais nem formato dos marcadores.

## Acervo e ícones
- Clique direito numa pasta cadastrada na raiz: ÍCONE / IMAGEM DA PASTA, RESTAURAR ÍCONE DA CATEGORIA ou PROCESSAMENTO AUTOMÁTICO DA PASTA. Importação de DLL/PNG/ICO/JPG pelo banco existente. Imagem importada é copiada para o armazenamento do aplicativo.
- Ao fechar o cadastro de pastas ou recarregar biblioteca, redesenha ícones dos arquivos na lista aberta e da busca, sem exigir reinício. Ícone individual vence o da pasta; restaurar volta à herança. A GRADE e os cartões são atualizados após personalização explícita. Subpastas comuns podem configurar processamento, mas ícone personalizado da pasta é para pastas cadastradas; subpastas não cadastradas mantêm símbolo de pasta.
- Compactação de atalhos AGORA (T), IR À HORA, ANT. +25, FUT. +1H (17 px, margens reduzidas).

## Áudio
- Requer FFmpeg local (ffmpeg.exe ao lado do EXE, PATH ou locais conhecidos C:/ffmpeg/bin e C:/msys64/mingw64/bin). Não incluído neste ZIP. Sem ele, ou se o cache ainda não estiver pronto, reprodução original com ajuste de saída limitado. Não parar o AR aguardando processamento.
- Clique direito em áudio > VOLUME E TRILHA DE FUNDO; ganho digital -30 a +20 dB, opção de silenciar, herdar pasta ou normalizar individualmente, compressor e alvo -23 a -14 LUFS (sugestão inicial -16). A trilha continua separada. Ganho legado convertido em dB, silêncio preservado. Configuração por caminho; substituição com tamanho/data alterados invalida cache.
- Ativar normalização nas pastas desejadas; padrão desligado. Verificação a cada 30s, um worker, até dois novos resultados por passagem e limites de tempo/arquivos. Compressor antes de loudnorm dinâmico e ganho adicional, limitador de picos de amostra -1,5 dBFS no áudio processado isolado. Não é limitador de toda a soma do AR nem garantia de true peak no resultado final.
- Cópias WAV 48kHz estéreo 16-bit, cache separado de até 1 GiB; não remove arquivos em uso. Limites de 128 MiB entrada, 256 MiB saída, 120s por render. Cache cheio requer limpeza manual com aplicativo fechado. Cache por caminho, tamanho, data e parâmetros, não hash integral da mídia.
- Aplicação nos novos disparos, incluindo decks preparados, direto, botoneira e pré-escuta. Um deck previamente carregado pode manter a cópia original; não trocar a fonte de um deck no AR. Repetir a pré-escuta após cache pronto. Não promete aplicação imediata em todos os decks futuros.
- Marcadores: VOLUME / TRATAMENTO e OUVIR PROCESSADO / OUVIR ORIGINAL (selecionar saída PRÉ segura e depois apertar PRÉ-ESCUTAR). A onda continua do original para preservar referência de marcadores. Não há redesenho da onda processada nesta revisão.
- TTS: opção de uniformizar na reprodução por cache, desligada por padrão, em ajustes de voz TTS; compressor/ganho de síntese anterior permanece. Cache opcional não substitui configuração de geração.

## Validação
- 105/105 testes existentes do núcleo reexecutados na build Linux da REV6.14.6B; fontes do núcleo, CMake e testes idênticos. Não são testes do código novo Qt.
- Filtros FFmpeg testados isoladamente com seno estéreo de 4 s: RMS original -46,08 dBFS, ganho +12 dB resultou -34,08 dBFS, normalização com compressor resultou -18,30 dBFS. Duração 4 s em todos. Não é validação integrada nem teste auditivo de voz.
- Qt6.8+ e Windows indisponíveis; interface e integração Qt não compiladas. Pendentes também testes de cache, segurança de transição, duração em arquivos reais, TTS, ganho em pré-escuta e AR, redimensionamento da interface e persistência. Limitações anteriores de BG na botoneira, backup de ícones e previsão com intro/outro permanecem.
- Fazer backup, extrair em pasta de fonte separada, executar GERAR_EXE_WINDOWS.bat. Testar fora do AR: ícones de pasta enquanto lista está aberta, restauração individual, ganho +12 dB em notícia de voz baixa, perfil automático, troca diária do arquivo, TTS, cache pronto e ausente, transições e monitor. Manter REV6.14.6B ou 6.14.5 em reserva.
