# CATARINA AUTOMAÇÃO FM — REV6.14.6D experimental

Base: REV6.14.6C. Pacote-fonte; não contém EXE nem FFmpeg. Preserve a instalação anterior, compile em pasta separada e teste fora do AR.

## Teste prioritário
1. Deixe ffmpeg.exe junto ao executável da automação (ou em ffmpeg/bin, bin, PATH). Abra marcadores de uma notícia e VOLUME / TRATAMENTO.
2. Selecione Sem normalização e +12 dB. Salve. Clique PROCESSAR AGORA. O painel de status mostra fila, processamento, erro real ou PRONTO com LUFS original e tratado. O tooltip exibe caminho do FFmpeg e do cache.
3. Escolha placa PRÉ distinta do AR. Clique OUVIR PROCESSADO e PRÉ-ESCUTAR. Alterne OUVIR ORIGINAL e PRÉ-ESCUTAR. A onda acompanha o arquivo selecionado. Nenhum original é regravado.
4. Para padronização, habilite Normalização individual (ou processamento automático da pasta), compressor Jornalismo ou Rádio Comercial, referência inicial -16 ou -14 LUFS, ganho extra 0 dB. O perfil TTS Potente é usado para TTS quando a opção de normalização de reprodução TTS está ativada. Teste com notícias reais.
5. Na GRADE, o rodapé do item selecionado apresenta FX PRONTO ou FX PENDENTE; o tooltip exibe a medição/diagnóstico. Tooltip do AGORA indica se o deck selecionou a cópia processada. PRONTO significa que a cópia existe, não que um deck já iniciado esteja usando-a.
6. Depois de PRONTO, insira/reproduza na GRADE. Decks futuros podem ser reconciliados com margem de pelo menos 15 segundos para o fim/entrada seguinte, verificação a cada 5 segundos após publicação. Decks iniciados não são substituídos. Em loop, pausa, transições próximas e modos manuais, a atualização é adiada. Nunca aguarda FFmpeg para iniciar um áudio; se o cache não estiver pronto, usa original com limite da saída. Valide a mixagem e as demais rotas no Windows.

## Alterações técnicas
- Fila serial de até 16 solicitações deduplicadas (botão manual tem prioridade sobre pedidos pendentes, não interrompe um job ativo). Erro FFmpeg visível, reexecução manual após erro, tentativa automática com espera de 60s. Sem bloqueio de processamento externo no AR.
- Filtros FFmpeg medem LUFS antes e depois no sinal estéreo, incluindo ganho, compressão e limitador. Perfis com parâmetros fixos distintos. Normalização em uma passagem; não garante alvo exato em todo material. Medição indisponível em silêncio/alguns áudios muito curtos. Ganho real pode ser limitado pela proteção de picos.
- Cache novo CacheAudioProcessadoD1, até 4 GB, não apaga caches anteriores nem arquivos em uso. Se atingir limite, feche automação e remova cópias D1 conforme necessário. Limites por job: fonte 128 MB, WAV 256 MB, tempo 120 s. Novo perfil ou alteração de fonte invalida cache pela assinatura de caminho, tamanho e data de modificação. Não há limpeza automática.
- Forma de onda do arquivo escolhido é analisada em worker; análises antigas são canceladas na troca. Não altera marcadores, identificação original, grades nem trilhas.
- Perfis são presets; parâmetros individuais de ataque, release, ratio e threshold não têm edição manual nesta revisão. LUFS e ganho são ajustáveis. Sem medidor de pressão sonora física/mesa de som.

## Validação
- 205 arquivos de núcleo/testes/CMake idênticos à base B compilada anteriormente. CTest dessa compilação executado novamente: 105/105 aprovados. Não é teste de integração Qt.
- TESTE_FFMPEG_REV6_14_6D.py: teste isolado dos filtros no FFmpeg Linux, sete casos, fonte sintética, duração e original preservados. Não substitui teste de locução real, integração de fila, cache, interface e decks.
- Qt 6 Widgets/Multimedia e compilador Windows indisponíveis neste ambiente. Compilação completa, audição, mixagem e teste no AR pendentes. Não gerar/substituir EXE de produção antes de homologar.
