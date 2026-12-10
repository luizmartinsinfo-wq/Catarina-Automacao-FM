# REV6.13.15 — Refrão automático, inserção na GRADE e marcadores

Base: REV6.13.14A. Sem alteração no motor AR ou nos perfis de mixagem.

- Pré-análise acústica local: exclusivamente registros MUSICA do acervo, um trabalho de baixa prioridade por vez, sugestões de 15 s (ajustável no menu do botão REFRÃO), priorizando novos registros. Não é um modelo treinado: utiliza repetição de características acústicas, intensidade, variação e pulso; pode sugerir um trecho que não é o refrão verdadeiro. Revisar quando necessário. Limite da pré-análise: 12 minutos; áudio curto/silencioso ou falha do decodificador pode não gerar sugestão. Desativável no menu do botão REFRÃO.
- Pontos manuais têm prioridade. As sugestões são independentes das marcações manuais e invalidadas quando tamanho/data de modificação do arquivo mudam. A onda estéreo é armazenada em cache local; reaberturas podem aproveitar o cache. A primeira decodificação continua dependente do formato, disco e codec. A pré-análise é progressiva, não imediata para toda a biblioteca.
- REFRÃO ouve apenas o trecho em PRÉ; REFRÃO+ insere somente o trecho no ponto futuro escolhido da GRADE, antes do item selecionado (ou em bloco vazio). O WAV estéreo PCM 16 bits é gerado sob demanda em `Refroes` ao lado de `playlist_operacional.json` no AppData, sem editar a música original. Reutiliza WAV válido para o mesmo trecho quando disponível. A duração é arredondada em segundos na GRADE. A inserção usa a transação normal da timeline, com proteção dos itens carregados/no ar e rollback se falhar o salvamento. Não modifica MAPA. Inserção exige perfil Admin. Preservar a pasta Refroes em backups/migrações. O WAV integra a programação operacional nativa; exportação/reimportação TXT e portabilidade pela rede ainda requerem integração própria. O limite de um trecho renderizado é 60 s.
- Editor: comandos de marcação junto aos respectivos campos, separação dos controles de refrão, preseleção da sugestão e onda armazenada em cache. Arquivos não analisados ainda são decodificados ao abrir.

## Teste no Windows, fora do AR
1. Fazer backup do executável e da programação. Compilar com GERAR_EXE_WINDOWS.bat.
2. Em pasta cadastrada como MUSICA, aguardar análise e conferir se a sugestão aparece na janela de marcadores; repetir a abertura para verificar o cache. Conferir que vinhetas e comerciais não são analisados.
3. Ouvir o trecho pela saída PRÉ, editar início/fim e salvar. Verificar que a análise automática não substitui a edição manual.
4. Selecionar um item futuro da GRADE, selecionar uma música no Acervo e clicar REFRÃO+. Conferir WAV, duração, ponto de inserção, salvamento e reabertura do programa. Repetir com o mesmo intervalo para verificar reutilização. Confirmar que MAPA e histórico não aceitam a inserção.
5. Conferir áudio, transições e CPU durante análise automática; desligar a pré-análise pelo menu REFRÃO caso haja impacto.

Validação nesta revisão: seis testes C++ do núcleo executados com CATARINA_BUILD_GUI=OFF. Qt/Windows, decodificador, geração WAV real, controles gráficos e operação em transmissão ainda não testados neste ambiente. Sem executável compilado.
