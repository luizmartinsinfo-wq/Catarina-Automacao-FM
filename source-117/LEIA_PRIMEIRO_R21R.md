# CATARINA AUTOMAÇÃO FM R21R — DELETE NA PLAYLIST

## Como compilar e abrir no Windows 11

1. Extraia **a pasta inteira** `CATARINA_R21R_COMPLETA` em local novo. Nao misture arquivos de versoes diferentes.
2. Clique em **`COMPILAR_E_ABRIR_R21R.bat`** (necessita MSYS2/MinGW64 + Qt 6 instalados, como nas versoes anteriores).
3. Se falhar, envie o arquivo **`COMPILACAO_WINDOWS_LOG.txt`**, gerado na raiz do pacote.
4. Teste com o AR desconectado do transmissor. Preserve a R21Q como versao de retorno.

## Mudanca da R21R

- Com a **Playlist em foco**, selecione uma linha de item FUTURO e pressione **Delete**: a mesma funcao do botao EXCLUIR e usada.
- PAUSA, TRILHA, TXT e demais itens futuros seguem a mesma regra de exclusao.
- A faixa NO AR e o historico continuam protegidos pelas regras da Timeline.
- Excluir da grade **nao apaga o arquivo de audio no disco**.
- O comando no menu do botao direito e a dica do botao EXCLUIR mencionam `(Delete)`.
- Identidade propria de versao (R21R) e importacao inicial de dados e configuracoes da R21Q, sem gravar a R21Q.
- Restante do motor, botoneira e layout herdados integralmente da R21Q.

## Teste operacional sugerido

1. Inicie com o AR isolado. Selecione um audio futuro da GRADE, clique na Playlist e pressione Delete. Confira se some da fila.
2. Teste Delete em PAUSA futura, TRILHA futura e MINI PLAYLIST/TXT futuro.
3. Com audio tocando, selecione o cartao AGORA e pressione Delete: o audio nao deve ser removido.
4. Tente uma faixa historica: deve permanecer protegida.
5. Digite em campos de busca/texto fora da Playlist: Delete nao deve excluir itens da GRADE.
6. Reinicie e confira se a Playlist editada ficou salva.

## Estado da validacao

Os testes do nucleo C++ podem ser executados sem Qt e sao registrados em `RESULTADO_TESTES_R21R.txt`.
A compilacao da interface Qt 6 e a operacao real de audio requerem teste no Windows.

## Ainda pendente, nao incluido nesta versao

- Nova barra unificada de icones coloridos e suas opcoes de personalizacao.
- Atalhos de teclado individuais configuraveis para os cartoes da botoneira.
- Transicoes MIX internas por marcadores da Mini Playlist.

Estas melhorias serao tratadas de forma completa, sem comprometer esta base homologavel.
