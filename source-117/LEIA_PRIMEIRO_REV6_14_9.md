# Catarina Automação FM — REV6.14.9 experimental

Base: REV6.14.8B. Fonte C++/Qt 6 para compilação Windows. Não contém EXE.

## Fontes de streaming
- No Acervo > COMANDOS, duplo clique ou clique direito em STREAMING para abrir o cadastro. Selecione Nova fonte para cadastrar outra URL.
- Salve nome, URL HTTP/HTTPS direta, duração, perfil de tratamento, ganho e reconexões. Cada URL salva aparece pelo nome no Acervo e mantém seu perfil em QSettings. Fontes antigas são preservadas.
- Arraste a fonte nomeada para GRADE/MAPA; a inserção usa o cadastro, sem diálogo. Arrastar STREAMING genérico usa a última fonte salva; se nenhuma estiver cadastrada, a inserção é recusada.
- Para programação recorrente, clique direito na fonte > COPIAR COMANDO PARA GRADE SEMANAL. Cole o comando no modelo semanal nos dias desejados, em um bloco FIXO (!19:00). A GRADE diária manual não é automaticamente repetida.
- Exemplo de estrutura (URL ilustrativa, não funcional): `!19:00 [STREAM:3600|A Voz do Brasil|https://example.invalid/live.mp3]`.
- As ocorrências guardam nome, URL e duração no TXT. Alterar URL cria outra fonte, sem alterar ocorrências já programadas. Alterar o FX da mesma URL afeta os próximos disparos; editar nome/duração afeta novas inserções. Para trocar a URL/duração em uma ocorrência já programada, atualize o respectivo modelo/ocorrência.
- Preserva o caminho nativo Qt como fallback do FX ao vivo da 8B. Duração de bloco FIXO termina pelo relógio; reconexão não reinicia a duração. Se ambos os caminhos falharem, segue a programação.

## Arquivos longos e Rádio Master
- Fonte até 8 GiB; WAV até 3500 MiB (cerca de 5 h a 48 kHz estéreo PCM 16 bits); tempo máximo de 30 min por etapa de FFmpeg; cache até 16 GiB; reserva de 512 MiB de espaço livre.
- Preparação em worker de baixa prioridade, priorizando até 16 arquivos de 10 min ou mais programados nas próximas 6 h (e blocos da última hora). Fila continua limitada; se o arquivo não estiver pronto, toca original.
- Progresso aproximado por duração e bytes, visível no diagnóstico dos marcadores. Tratamento original preservado. Rádio Master é opção adicional no compressor por arquivo/pasta: equalização, crossover de três bandas, compressores, normalização e limitador. Recomenda-se testar -10 a -9 LUFS e ganho adicional 0 dB, evitando excesso de compressão. Não é o perfil do streaming ao vivo, que tem DSP separado.
- O cache é limpo automaticamente somente na inicialização, após obter o lock exclusivo e antes de criar os players: se exceder 12 GiB, remove WAVs gerados mais antigos até 10 GiB; também tenta recuperar espaço se houver menos de 2 GiB livres. Não remove arquivos durante a reprodução. Não apaga diretórios temporários pendentes. Se atingir o limite durante operação contínua, será preciso uma manutenção com todas as versões fechadas. O cache é regenerável, os originais não são removidos.
- Tooltip AGORA diferencia cópia tratada selecionada e original em reprodução. VU é medição dos buffers de áudio dos players, não medição física da placa. A meta de LUFS não é garantia de pressão ou ausência de distorção em todos os materiais.

## Homologação
1. Extraia em uma pasta nova. Mantenha a versão anterior para reserva. Compile GERAR_EXE_WINDOWS.bat (sem gerar EXE neste ambiente).
2. Teste fora do AR: cadastre uma URL, salve, feche/reabra, arraste a fonte. Configure o modelo semanal nos dias desejados. Teste conexão e pré-escuta processada em placa separada.
3. Teste uma gravação longa da Voz do Brasil em Marcadores > VOLUME / TRATAMENTO > Rádio Master ou Rádio Comercial > PROCESSAR AGORA. Aguarde PRONTO, confira LUFS e compare original e tratado. Depois verifique AGORA no AR isolado.
4. Teste a proteção de fala, botoneira e atualização das pastas, preservadas da 8B.

Validação local: 7 testes de FFmpeg com áudio sintético; MP3 de 3600 s processado integralmente. Três testes C++ de núcleo (streaming, DSP ao vivo e proteção de fala) em Debug, incluindo TXT semanal real de duas datas. A GUI Qt, publicação do cache no Windows, placa física, conexão externa e sonoridade real ainda não foram homologadas. Sem teste completo de todas as rotinas. Não substitua a versão estável no AR antes de validar.
