# CATARINA AUTOMAÇÃO FM — REV6.14.7 (experimental)
Base: REV6.14.6D FIXC, preservada a publicação WAV em diretório temporário e o motor de reprodução.

## Acervo
- A pasta aberta é monitorada pelo QFileSystemWatcher, com debounce de 450 ms e verificação assíncrona a cada 10 s (inclusive rede, quando acessível).
- Inclusões, exclusões, renomeações e substituições detectadas por caminho/tamanho/mtime atualizam os itens sem reconstrução integral. Busca, seleção por caminho, rolagem e pré-escuta são preservadas quando possível. Não altera arquivos da GRADE, MAPA, histórico nem o áudio já iniciado.
- Novos/substituídos observados na pasta aberta são encaminhados ao processamento depois de 6 s sem nova alteração detectada e nova checagem do tamanho/mtime, se configurado. Se o worker estiver ocupado, a tentativa é repetida; a fila é limitada. O scanner anterior de 30 s continua ativo para pastas configuradas, mesmo fechadas. Uma cópia em andamento que não altere metadados não pode ser identificada com certeza. O renderizador também confere identidade antes e depois do processamento. Arquivos .txt não são tratados pelo FFmpeg.

## Tratamento por pasta
Clique direito na pasta > Processamento automático da pasta. Escolha normalização inteligente, somente aumentar ou ganho manual. Ajuste o alvo (-23 a -8 LUFS), ganho adicional (-30 a +20 dB) e perfil (quando normalizar). A meta final é referência + ganho, limitada superiormente a -8 LUFS. Para rádio forte: Rádio Comercial, -14 LUFS, +5 dB (meta -9 LUFS) ou -9 LUFS e 0 dB. O modo somente aumentar mede o áudio antes e não aplica compressor/ganho caso já esteja suficientemente alto; a proteção de picos pode ainda reduzir picos.
Em Volume / tratamento individual, o ganho pode herdar a pasta ou substituir o valor. Ajustes antigos individuais explícitos são mantidos, inclusive 0 dB. Não se somam ganhos individual e de pasta. Modo sem normalização mantém o ganho selecionado.
GRADE, MAPA, Botoneira e pré-escuta consultam a cópia pronta; se indisponível, original. A troca do arquivo já em reprodução não é feita. O cache anterior não é removido automaticamente; a nova assinatura exige reprocessamento, respeitando limite de 4 GB e fila existente. Originais preservados.

## Instalação e validação
Extraia em pasta nova, execute GERAR_EXE_WINDOWS.bat e teste fora do AR. Mantenha a FIXC como reserva. Não há EXE no pacote. Teste adicionar, excluir, renomear, substituir a previsão mantendo nome e caminho, e dispará-la pela Botoneira. Verifique status PRONTO e LUFS nos marcadores. Teste também pasta de locuções, TTS, caminhos de rede e estabilidade do AR. Qt 6.8/Windows indisponíveis neste ambiente: interface e monitor ainda não homologados. Os testes FFmpeg são isolados, com sinais sintéticos, não testes de GUI.
