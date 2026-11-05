# Catarina Automação FM — shell Qt 6 (Etapa 2J)

Interface **experimental e incompleta**, feita em C++17 com Qt Widgets e Qt Network. As versões 2A até 2H e a base 1J continuam preservadas em cópias separadas. **Não usar para transmissão de rádio.**

## Modelo

- O **motor Go** continua sendo a autoridade sobre áudio WASAPI, fila e grade. A janela Qt nunca reproduz áudio diretamente.
- A janela lê `sessao-local.json` em `QStandardPaths::GenericConfigLocation/CatarinaAutomacaoLAB2M`, valida `127.0.0.1:<porta>` e o token de sessão antes de enviar chamadas HTTP. Se o arquivo permanecer após queda do motor, tenta reiniciar o processo; um mutex nomeado impede duplicação do motor sobre o mesmo banco no Windows.
- Se não encontrar sessão, tenta iniciar um **motor separado**, executável futuro denominado `Catarina_Automacao_FM_Motor.exe`, via `QProcess::startDetached`, passando `-native-shell -data <pasta-do-laboratorio> -port 0`.
- O motor Go gera porta aleatória local e não inicia Chrome quando recebe `-native-shell`.
- Monitoramento: `GET /api/native-program?status=1` (dados do WASAPI) e `GET /api/automation-health` (tamanho da fila e identidade da próxima entrada), sem alterar a programação.
- O operador escolhe uma **placa física WASAPI** em `GET /api/native-program` e ajusta o volume inicial. Nenhuma placa é selecionada silenciosamente.
- **PLAY da fila**: para áudio/HC em MP3, primeiro `POST /api/take` com `nativeOfficial=true`, `nativeQt=true` e `expectedEntryId`, depois `POST /api/native-program` com `action=play`, dispositivo e volume. O motor confere novamente a entrada; aceita TTS preparado e HC de arquivos. Para `@PAUSA` com áudio parado usa `POST /api/native-qt/grade-pause`; para `@LEITURA:<código>` usa `POST /api/native-qt/grade-reading`, ambos sem iniciar WASAPI. Se o driver falhar, a janela usa `action=restore` para tentar devolver a entrada sem duplicá-la.
- **Continuidade Qt 2J**: após confirmação do PLAY, a janela solicita `POST /api/native-qt/continuity` com `action=arm` e a sessão física WASAPI. Somente o motor iniciado com `-native-shell` aceita esse modo. A cada 3 segundos, o Go atualiza a programação TXT/MAPA, verifica horário, próxima entrada, pausa, controle exclusivo e mudanças da grade. No intervalo seguro, prepara **arquivo direto, faixa já sorteada de pasta, TTS previamente gerado ou HC de banco HHMM.mp3** para reserva automática de PCM. A fila só é consumida depois de o mixer aceitar o próximo áudio; falhas na persistência tentam desfazer a reserva.
- O botão **AUTO: LIGADO/DESLIGADO** permite ao operador armar ou desarmar a continuidade enquanto a saída OFICIAL está tocando, sem interromper a música atual. Uma próxima faixa já preparada poderá continuar na reserva.
- Fechar **somente a janela** mantém a autorização de continuidade enquanto a sessão Qt original continuar sendo a dona do áudio. Transferir o controle ao navegador ou usar STOP desarma automaticamente esse mecanismo. Não existe reprodução dupla deliberada.
- Para códigos `@PASTA`, a continuidade exige `SelectedTrackID` predefinido pelo sorteio normal. Revalida categoria, localização da pasta, identidade exata e existência do arquivo antes de reservar e novamente ao consumir a fila. **Nunca realiza um novo sorteio durante o handoff.** Sem preseleção segura, deixa a pasta na fila e solicita operação pela interface anterior.
- Um TTS (`@TTS` ou `@SMART`) somente é liberado se `Speech` contiver MP3/WAV válido, ainda fresco para o **horário projetado** da próxima reprodução, com assinatura e contexto atuais e sem trilha de fundo. **Na 2F, o motor pode iniciar a preparação do TTS automático de 15 a 110 segundos antes da troca**, em goroutine separada do relógio, somente com continuidade Qt armada, controle WASAPI exclusivo e sem pausa ou horário prioritário iminente. Cada tentativa dura no máximo 40 segundos; até 2 tentativas por entrada, separadas por pelo menos 25 segundos. Não prepara TTS em modo manual, leitura em texto ou com trilha. **Não há chamada à nuvem no callback do mixer ou no PLAY Qt.** O indicador `qtNextReady` informa se a próxima entrada já está pronta.
- **PAUSA programada**: se o próximo item da fila for `@PAUSA`, quando faltarem até 8 segundos do áudio atual, o motor confirma sessão, horário, grade e posição antes de marcar `PauseHold`/`HoldEntry`. A música atual não é interrompida; a próxima não avança. Depois do fim físico da faixa, o operador pode clicar **RETOMAR GRADE**, que chama `POST /api/resume` sob controle Qt exclusivo. Se `@PAUSA` já estiver no topo quando não há áudio, **EXECUTAR PAUSA** usa `POST /api/native-qt/grade-pause`. A pausa de transporte e a pausa da grade continuam ações distintas.
- **HC por arquivo**: `@HC` resolve exclusivamente o banco cadastrado no modo **files**, com arquivo MP3 `HHMM.mp3` do minuto projetado de início. O motor valida pasta, configuração, presença de arquivo regular e identidade de minuto antes de reservar e novamente ao consumir a fila. Não tenta gerar hora via TTS ou Windows nesse caminho. Sem arquivo correto ou válido, a entrada fica na grade.
- **Leitura manual nativa (2H)**: `@LEITURA:<código>` com TXT não vazio e sem trilha de fundo é retido com `PauseHold`/`HoldEntry` quando faltam até 8 segundos da música em execução, sem cortar o áudio. Se estiver no início com o áudio parado, **ABRIR LEITURA** executa `POST /api/native-qt/grade-reading`. O Go usa o leitor TXT existente (UTF-8/UTF-16) e valida a entrada antes de consumi-la. Quando o áudio termina, Qt abre uma janela de leitura não modal com o TXT atual via `GET /api/native-qt/held-reading`. Fechar a janela não libera a grade; **CONCLUÍ A LEITURA** usa `POST /api/native-qt/finish-reading` com identidade da entrada retida e somente depois permite próximo PLAY. Botão **LER TEXTO** reabre a janela se necessário. Nenhum texto é enviado à reprodução WASAPI.
- A continuidade **não resolve ainda** HC por TTS/voz Windows, leituras com trilha de fundo, falha de geração TTS ou TTS que exige trilha/mixagem. Nestes casos, não pula nem consome a entrada: é necessário atendimento do operador ou a interface anterior. Também não substitui uma bateria de testes reais em Windows. Requisições HTTP agora têm prazo de resposta, e o motor impede abertura concorrente da mesma pasta LAB.
- A janela de reserva 2J permite preparar com **0,75 a 45 segundos restantes** na faixa atual (somente Qt); a proteção LAB-1J anterior permanece em 10 a 30 segundos. O relógio ainda verifica a cada 3 segundos: vinhetas muito curtas podem terminar antes de uma reserva segura. Esta etapa não promete continuidade 24/7.
- Controle exclusivo: `POST /api/lease` com `owner` Qt; comandos `POST /api/native-program` exigem esse controle. Ao clicar em **Abrir interface atual**, a janela libera o controle com `POST /api/lease/release` e abre a interface antiga no navegador local.
- Encerrar **somente a janela** não termina o motor. Durante a sequência TAKE → PLAY → eventual restauração, fechar a janela fica bloqueado para não perder uma operação em andamento.

## Escopo desta primeira interface

| Recursos presentes | Ainda não implementados |
| --- | --- |
| Estado do motor e faixa em reprodução | Continuidade automática de todos os tipos de comando |
| PLAY de áudio, pasta, TTS pré-gerado ou HC em arquivo, com saída confirmada | HC por TTS/Windows |
| Continuidade de música, pasta sorteada, TTS automático e banco HC | Pastas não sorteadas, TTS manual ou com trilha |
| PAUSA da grade segura, retomada manual e PAUSA física separada | Encadeamento automático de comandos especiais não suportados |
| Janela de leitura TXT, PAUSA até confirmação do locutor | Leitura manual que dependa de trilha de fundo |
| Artista, título, tempo e tamanho da fila | Rotinas de MAPA, GRADE e agendamento na janela Qt |
| PAUSAR/RETOMAR, PRÓXIMO preparado, PARAR | Botões, pré-escuta e edição de mídia em Qt |
| Transferência explícita para a interface antiga | Seleção de saídas adicionais (BOTÕES/PRÉ-ESCUTA) |

## Compilação portátil Windows 64 bits

Qt >= 6.5 (módulos **Widgets** e **Network**), CMake >= 3.21, compilador C++17 Windows e Go >= 1.24. Na raiz do código, execute `Build-Windows-LAB2M.ps1 -QtPrefix 'C:\Qt\6.8.3\msvc2022_64'` em um PowerShell com essas ferramentas disponíveis. Para Qt MinGW, use também `-Compiler mingw`. O script executa testes Go, compila **os dois executáveis** e chama `windeployqt` para copiar DLLs e a plataforma `qwindows.dll`, gerando um ZIP portátil em `dist`.

1. Monte os dois executáveis lado a lado. O motor usa `-H windowsgui`, e a janela Qt solicita `-native-shell -data .../CatarinaAutomacaoLAB2M`.
2. Extraia o ZIP completo, sem remover as DLLs; execute a janela Qt, não o motor isoladamente.
3. Teste **somente em laboratório**, sem transmissão ao vivo. Este ambiente não compila nem executa o Qt Windows, portanto a verificação nativa final depende de um computador Windows com Qt/Visual Studio.

**Não é um instalador e não existe garantia de estabilidade 24/7 antes da validação nativa em Windows.** O EXE Go compilado separadamente pode iniciar a interface antiga no navegador, mas não substitui a janela Qt.
