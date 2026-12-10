# CATARINA AUTOMACAO FM — R21Z18F REV6.3 — TTS PROMPTS E BLOCOS

Correcao direcionada ao comando RECADOS (BOM DIA 87) que aparecia como NAO LIBERADO, NAO GERADO e WAV NAO EXISTE mesmo tendo prompt salvo.

## Problema encontrado

Nas REV6/REV6.2 a regra `canGenerate()` exigia texto manual (`textoManual`) e data (`dataTexto`) para qualquer comando diario. Um bloco de programa que so tem PROMPT nao podia gerar a locucao, embora estivesse em automatico. O gerador em segundo plano repetia a restricao. O texto de teste produzido na aba Produzir e separado do texto manual do atalho, por isso o operador podia ouvir uma previa e a GRADE continuar sem WAV.

## Mudancas

- Blocos diarios com prompt (no comando OU no programa) podem criar texto atual e voz no dia de execucao, sem exigir textoManual.
- A geracao so roda para a data local do Windows; nunca gera antes audio diario de data futura, nem reproduz de dia anterior.
- Quando existe texto manual, o carimbo dataTexto continua obrigatorio no dia correto: impede reaproveitar noticias/revisoes antigas.
- Validador do WAV aceita modo prompt: exige arquivo, manifesto, assinatura, data do artefato e integridade SHA-256, mas nao exige dataTexto se o texto foi gerado a partir de prompt.
- Janela de detalhes exibe o prompt efetivo quando o texto ainda nao existe, em vez de informar genericamente "Texto ainda nao gerado".
- Gerador integrado aceita tambem o prompt definido no programa, nao apenas no bloco.
- Nome do EXE gerado corrigido para REV6_3 para impedir confusao com builds anteriores.

## Como testar no Windows 11

1. Extrair o ZIP em PASTA NOVA. Fazer backup do arquivo `catarina_tts_dados_v5.json` antes de editar cadastros. Nunca apagar dados existentes.
2. Rodar `GERAR_EXE_WINDOWS.bat` (gera fonte compilada; nao e EXE pronto).
3. Com a AR isolada do transmissor: selecionar o atalho RECADOS, confirmar que existe um prompt e um locutor, inserir numa posicao futura da GRADE com `GERAR AUTOMATICO`.
4. Observar GERANDO > PRONTO, abrir DETALHES e checar o texto da locucao; entao testar PRE e saida AR.
5. Para reproduzir exatamente o texto ouvido no Estudio, salvar esse texto no campo `Texto final` do comando, datado hoje; caso deixe somente PROMPT, a GRADE gerara um novo texto no momento da solicitacao.

## Escopo

Preserva a Hora Certa Google que funcionou na REV6.2, e a Hora Certa nativa (banco gravado), credenciais e APIs. Nao altera a estrutura da timeline nem o player AR.

## Validados localmente

`g++ -std=c++20 -Wall -Wextra -pedantic -I src/core tests/tts_content_policy_test.cpp -o /tmp/tts_policy_rev63 && /tmp/tts_policy_rev63` — 27 asserts passaram.
A interface Qt6 e as chamadas reais ao Gemini/Google TTS requerem teste em Windows.
