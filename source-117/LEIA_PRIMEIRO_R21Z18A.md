# CATARINA AUTOMACAO FM — R21Z18A (CORRECAO WINDOWS)

## Por que esta nova compilacao

O Windows compilou integralmente o R21Z18, inclusive os executaveis
CatarinaAutomacaoFM, CatarinaSupervisor e CatarinaRestaurador, mas o teste
BackupDadosSemAudioR21Z18 terminou em 0xC0000602 durante a criacao do backup.
Esse codigo de saida e produzido pelo qFatal do proprio teste, nao por
um erro do compilador.

**Causa provavel identificada no codigo:** o gerenciador de backup mantinha aberto o arquivo
AJUSTES_DO_CATARINA.ini durante a publicacao por renomeacao da pasta temporaria.
Em Windows um arquivo aberto pode impedir a renomeacao da pasta que o contem.
Agora a leitura esta completamente encerrada ANTES da publicacao. O teste Qt
mostra a mensagem de erro real se surgir outra falha, e o BAT so copia os
executaveis para dist DEPOIS do teste de backup passar.

**Sem remendos:** a R21Z18A e o codigo completo, baseado diretamente na R21Z18;
nenhum ZIP da R21Z17 deve ser misturado. Mantidos os recursos de backup sem
MP3/WAV, supervisor, recuperacao de Playlist e restaurador externo. A configuracao
anterior da R21Z18 e, na falta dela, da R21Z17 e importada sem modificar a origem.

## Compilacao

No Windows 11 com MSYS2/Qt6 existentes, execute GERAR_EXE_WINDOWS.bat dentro
DESSA pasta. Teste com AR fisicamente isolado. **Nenhum EXE acompanha este ZIP.**
O programa so deve ser avaliado apos o teste Qt de backup passar 1/1.
Se falhar, envie COMPILACAO_WINDOWS_LOG.txt, agora com mensagem detalhada.

## Verificacoes importantes

- Criar backup contendo JSON/TXT/INI, confirmando ausencia de MP3 e WAV.
- Verificar SHA-256 e restaurar em local de teste, nunca sobre a emissora no AR.
- Testar o supervisor e a retomada sem disparo automatico de audio.
- Nao substituir a R21Z17 estavel ate a validacao do audio/Qt Windows.

---

# CATARINA AUTOMACAO FM — R21Z18
## Backup de dados sem audios, restauracao assistida e recuperacao de falhas

Base: **R21Z17 PRE-ESCUTA LOCUCOES + BG**, mantida integralmente.
Esta entrega e **CODIGO-FONTE COMPLETO**, nao um executavel pronto.
O EXE so e gerado por comando explicito do operador no proprio Windows.

### 1. Ajustes > Sistema e Backup

1. Escolha uma **unidade externa ou pasta de rede**, separada do disco do Windows.
2. Ative o backup automatico. Intervalo inicial: **60 minutos**, ajustavel de 15 a 1440.
3. O Catarina publica cada copia em uma pasta propria SOMENTE apos concluir todas as gravacoes. Manifesto + SHA-256 permitem conferir os dados.
4. No backup automatico, sao mantidas **10 copias verificadas** por padrao; copias manuais e de versoes anteriores nao sao eliminadas pela retencao automatica.
5. Use **VERIFICAR UM BACKUP** regularmente. Conferir nao altera dados.
6. O backup e feito em tarefa separada; nao abre/fecha arquivo de audio nem altera AR.

**Incluidos**: arquivos `.json`, `.txt`, `.ini` de AppData/LocalAppData (cadastros, marcadores, botoes, registros de usuario e grades), TXT de GRADE/MAPA, TXT do RDS e exportacao de ajustes do Registro do Windows. No diario, copia a geracao ATIVA e a anterior, quando disponivel. O manifesto nao valida a origem contra adulteracao maliciosa: ele detecta alteracoes ou corrupcao dos arquivos copiados.

**NAO incluidos**: MP3, WAV, FLAC, WMA, OGG, jingles, musicas, locucoes, comerciais, vinhetas e trilhas. Copie essas pastas separadamente. O backup nao inclui instalador, DLLs ou executavel. Credenciais/preferencias exportadas podem ser sensiveis: proteja o local do backup.

### 2. Depois de formatar Windows

1. Instale ou copie o Catarina e o ambiente de execucao Qt, ou use o pacote `dist` completo que voce preservou separadamente.
2. Com TODAS as versoes do Catarina fechadas, execute `RECUPERAR_DADOS_APOS_FORMATACAO.bat` (abre o `CatarinaRestaurador.exe` da pasta `dist`).
3. Selecione uma pasta `Catarina_Backup_...`; o programa verifica todos os arquivos e hashes ANTES de substituir qualquer dado.
4. Defina novos destinos GRADE, MAPA, RDS. AppData/LocalAppData sao calculados para a instalacao atual.
5. O restaurador salva previamente os arquivos existentes em `RECUPERACAO_R21Z18_ANTES_...` e reverte em caso de erro de gravacao.
6. Copie suas musicas, vinhetas, comerciais, locucoes, trilhas e vozes de Hora Certa **separadamente**.
7. Abra o Catarina com AR isolado. Verifique caminhos de Acervo, arquivos ausentes, discos/letras, perfis de audio e saídas AR/Botoes/Pre-escuta antes de transmitir.

**Importante:** a configuracao guarda caminhos completos das pastas; se a letra da unidade de audio mudar, talvez seja preciso relocalizar as pastas do Acervo. Isso NAO e feito automaticamente por este restaurador. O RDS tem arquivo no diretorio de execucao, em `dist/RDS`.

### 3. Falha, travamento e reinicio

- `CatarinaSupervisor.exe` e um processo sem audio que monitora o PID do Catarina e recebe um checkpoint a cada **5 segundos** (IDs de item atual/proximo, geracao, posicao).
- Em encerramento inesperado, ou interface sem responder por **45 segundos**, o monitor aguarda a cessacao do processo anterior ANTES de tentar novo processo. Sao permitidos **ate 2 reinicios em 10 minutos**; se repetir, o sistema exige intervencao do operador.
- Na reabertura apos falha, o Catarina mostra a faixa que estava tocando e o ID seguinte do ultimo checkpoint. Pode **preparar o proximo item sem tocar**, mas somente se a geracao nao mudou e os IDs sao consecutivos.
- O audio **nunca volta ao AR sem confirmacao do operador**. Conferir transmissor, canal e proximo item antes de tocar PLAY.
- Se o manifesto oficial do diario estiver corrompido, a aplicacao NAO ressuscita automaticamente a versao anterior. Essa situacao requer verificacao e recuperacao de um backup valido.
- O checkpoint nao e um gravador de som: nao recupera o audio cortado pela queda do Windows, a posicao exata de um audio em memoria, nem pode garantir ausencia de silencio apos travamento.

### 4. Compilacao Windows

Use `GERAR_EXE_WINDOWS.bat`. O script compila **tres executaveis**: `CatarinaAutomacaoFM.exe`, `CatarinaSupervisor.exe`, `CatarinaRestaurador.exe`, mais o teste Qt de backup; depois gera o identificador `CatarinaFM_R21Z18_RECUPERACAO.exe` e inclui as DLLs do Qt na pasta `dist`. Nunca misture a pasta `dist` com executaveis antigos.

### 5. Testes obrigatorios em Windows (AR desconectado do transmissor)

- Fazer backup contendo JSON/TXT e pastas com MP3/WAV. Confirmar que **nenhum audio** esta no backup.
- Verificar hash; danificar uma copia de teste para conferir que a restauracao rejeita corrupcao.
- Testar restauracao EM UMA SEGUNDA instalacao, sem sobrescrever a emissora no ar.
- Reiniciar com AR isolado, matar o processo de teste e confirmar se o supervisor detecta e reinicia.
- Simular 3 falhas dentro de 10 minutos; a terceira deve impedir nova abertura automatica.
- Conferir que a tela oferece somente o proximo ID verificado; nenhum comercial antigo deve tocar automaticamente.
- Desativar o supervisor e ativar novamente nos Ajustes, com reinicio para aplicar.

### Limites dos testes feitos nesta entrega

**69/69 testes do nucleo C++** aprovados neste ambiente Linux, inclusive a nova regressao anti-repeticao e anti-loop. O novo teste Qt de backup, a compilacao Qt6/Windows, o monitor Win32, dispositivos AR reais e o assistente QtWidgets **ainda precisam ser compilados e validados no Windows**. Nao substituir a R21Z17 em producao antes dessa homologacao.
