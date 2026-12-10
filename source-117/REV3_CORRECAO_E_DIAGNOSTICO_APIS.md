# Catarina Automacao FM R21Z18F REV3 - diagnostico das APIs

## Motivacao
No mesmo computador as APIs funcionaram no Catarina Estudio, mas o TTS integrado da Automacao retornou 401 na geracao de texto e 403 na voz Google. Portanto, comparar o comportamento do cliente e indispensavel; nao se deve concluir que as chaves sao invalidas.

## Alteracoes no codigo
- Centralizacao do cabecalho HTTP para Google (`x-goog-api-key`) e OpenAI (`Authorization: Bearer ...`).
- Mesma criacao de requisicao em geracao de texto, voz e testes.
- Bloqueio de redirecionamentos HTTP automaticos nas chamadas autenticadas.
- Limpeza apenas de espacos e quebras acidentais nas pontas da chave.
- Gravacao WinCred conferida com leitura de volta. Em erro de gravacao, mantem a chave digitada na tela para repeticao sem redigitacao.
- Na aba Configuracoes, botoes **Testar Google texto**, **Testar Google voz** e **Testar OpenAI texto**. Cada teste usa o mesmo endereco que a producao (o teste de voz pode consumir uma pequena cota de audio).
- Diagnostico exibe somente provedor, host, endpoint, modelo, cabecalho presente (sim/nao), HTTP e descricao expurgada de segredos. Nao escreve API key no log.
- Mensagens para 401 e 403 mais especificas, sem reenvio automatico de requisicoes negadas.

## Como testar
1. Extrair esta revisao em uma NOVA pasta, sem apagar ou sobrescrever a R21Z18E homologada.
2. Executar `GERAR_EXE_WINDOWS.bat` com MSYS2/Qt6 ja instalados. Sera criado `dist/CatarinaFM_R21Z18F_REV3_API.exe` se a compilacao terminar com sucesso.
3. Abrir o TTS > Configuracoes. **Nao e necessario colar novamente as chaves** se o painel as marcar como armazenadas.
4. Verificar se os modelos selecionados sao os esperados. Executar os 3 testes individualmente e guardar uma captura de cada resultado, sem copiar chaves para a conversa.
5. Comparar o resultado de voz com o Catarina Estudio no mesmo computador. Se 401/403 persistir, verificar a diferenca de endpoint, modelo, configuracao de rede e origem da credencial; o diagnostico delimita qual problema ocorre.
6. So depois tentar gerar locucao e Hora Certa. Testar sem conectar a saida AR ao transmissor.

## Escopo da validacao
O motor C++ central permanece igual ao REV2. O codigo de interface Qt6/Windows nao pode ser compilado neste ambiente Linux sem o kit Qt6 e as APIs Windows. **Esta versao NAO e um executavel compilado; e codigo-fonte para compilar e testar no Windows.** Nao ha como garantir a resolucao remota sem executar o diagnostico usando as credenciais locais.
