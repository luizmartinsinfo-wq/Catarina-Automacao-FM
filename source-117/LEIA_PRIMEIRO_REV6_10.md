# Catarina Automacao FM — REV6.10 (primeira etapa da mini playlist TTS)

Base: REV6.9.1, preservada. Codigo-fonte para compilar no Windows com o BAT existente. Nao foi gerado EXE neste ambiente.

## Fluxo
1. No Estudio TTS > Produzir, escreva ou gere o texto. Clique ENVIAR TEXTO PARA MINI PLAYLIST / LEITURA. A operacao cria um TXT com nome unico na pasta LEITURA/TXT e um perfil local. Nao chama API de voz, nao reproduz e nao altera a GRADE.
2. Na Automacao > LEITURA, atualize a lista e abra o TXT. Configure os cartoes Entrada, Trilha em loop e Saida. No novo tipo de TXT esses tres audios sao opcionais; botao direito no cartao remove o audio. O slider controla apenas a trilha.
3. Para leitura ao vivo, deixe Locucao gravada desmarcado. Para voz gravada, gere o audio no Estudio ou escolha um WAV/MP3 correspondente ao texto. Marque Locucao gravada e associe o arquivo. Nao confie em uma voz de outro dia/bloco; o arquivo e associado manualmente. Se editar o texto na janela e salvar, a associacao e limpa.
4. Arraste o TXT da aba LEITURA para a GRADE. Quando o cursor chegar a ele: entrada (se configurada), trilha em loop, leitura ou voz, saida (se configurada), retorno a GRADE. Na leitura ao vivo, clique LIDO/ENCERRAR; na gravada, o fim da voz inicia a saida. STOP/PROXIMO/FIXO cancelam a sequencia via mecanismo anterior. Falha de arquivo/configuracao segue a politica de LEITURA existente (aguarda operador ou para AR, nao pula silenciosamente).
5. O perfil e salvo por caminho do TXT no QSettings local. TXT tradicionais continuam exigindo os tres audios e conservam o fluxo antigo. A mini playlist usa a saida AR e respeita o volume/mute AR. Configurar o TXT nao toca audio.

## Limites desta etapa
- Nao vincula automaticamente a mini playlist aos atalhos ou blocos TTS; cria um item TXT separado, com selecao manual de voz e trilha. Nao herda automaticamente as trilhas por programa.
- Nao muda a geracao/ganho dos WAVs TTS da GRADE; usa o arquivo de voz selecionado como esta. Nao acrescenta limitador, normalizacao ou ducking na mini playlist.
- A duracao de leitura permanece uma barreira manual/indeterminada na previsao da GRADE, inclusive quando se associa um WAV; nao foi recalculada nesta etapa.
- Nao implementa Meteored; esta na etapa REV6.11, sujeita a chave/licenca/contrato da API.
- Sem Qt6 no ambiente de preparacao; os testes de nucleo nao validam a nova interface ou os players. Testar no Windows fora do transmissor: TXT antigo, texto sem trilha, leitura com trilha, voz gravada com vinhetas, STOP/PROXIMO, mute AR, reabrir perfil, audio ausente e retorno a GRADE.
