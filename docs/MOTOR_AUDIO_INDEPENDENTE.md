# Catarina 1.0.16 — isolamento do motor de áudio

Estado: especificação inicial, não implementada nem homologada. Base: candidato 1.0.15, com reconhecimento A/B e trilhas aprovados pelo operador. Não promover esta branch ao AR.

## Incidente
Em 09/12/2026, versão 1.0.14: 06:07, 07:32 e 13:00, swresample-7.dll +0x1AB2E; 15:13, Qt6Core.dll +0xE6CA4. Exceção 0xC0000005. Causa raiz ainda não confirmada. A 1.0.15 desloca a varredura de locuções para worker e preserva relatórios do supervisor, mas não modifica o motor. Isolamento contém falhas entre processos; não corrige por si só erros do decodificador.

## Responsabilidades
- CatarinaAudio.exe: processo sem widgets, dono exclusivo de timeline de execução, fila comprometida, decks, saídas, mixagem, trilhas, fixos, streaming, relógio e comprovação. Todos os objetos multimídia têm thread proprietária e encerramento serializado; callbacks antigos invalidados por geração. Nenhuma referência de objeto atravessa IPC.
- CatarinaFM.exe: interface, edição, acervo, pré-escuta independente, geração TTS existente. Envia operações de programação e controle; recebe estado. Fechar ou cair não implica STOP. A botoneira que vai ao AR é comandada ao motor.
- CatarinaSupervisor.exe: monitorar ambos separadamente, recuperar somente após falha não intencional. Não terminar motor saudável por falha de interface. Reutilizar supervisor existente, não criar segundo supervisor concorrente.
- Um instalador, mesma raiz, dados e configurações existentes preservados. Não alterar geração TTS nem reconhecimento de locuções da 1.0.15.

## IPC local proposto
QLocalServer/QLocalSocket, acesso restrito ao usuário de operação, endpoint por instalação, um motor único. Frames com tamanho máximo, versão, tipo e requestId. Processar comandos em fila serial no dono do estado; sem chamadas bloqueantes na GUI. Handshake, snapshot, eventos numerados e reconexão. Revisões da fila, IDs estáveis e deduplicação de comandos mutantes. Comandos: play, pause, stop explícito, next, cue, gain, device, cart, atualização do futuro por revisão. Estado inclui mode, item atual, posição, próximo, revisão, dispositivos, timestamp e geração do processo. Evento atrasado de deck antigo não pode avançar fila nova. Uma única autoridade escreve checkpoint e comprovação. Rejeitar atualização antiga sem reescrever histórico ou faixa atual. UI não deve lançar áudio de AR por conta própria ao perder IPC.

## Recuperação
Checkpoint atômico em disco, intenção de execução distinta de estado observado, identificadores de ocorrência, data civil, posição, dispositivos e modo. Supervisor com heartbeat independente da interface e backoff limitado. Reinício do motor após crash tenta retomar ocorrência/posição quando possível; live stream e fixos reavaliados pelo horário real. Nunca retomar após parada deliberada; não repetir comerciais comprovadamente executados. Registrar falhas e decisões, sem pop-up bloqueante. Evitar reinício infinito; contingência de áudio local validado, com política explícita de saída e sem dois motores disputando dispositivo. Capturar minidumps e preservar símbolos da build exata, inventário/versões Qt e FFmpeg. Não enviar dumps publicamente.

## Fases
1. Reconstruir código base ZIP 1.0.6 + patches 107–115, mapear dependências de MainWindow, players, timeline e watchdog. Fixar dependências e gerar símbolos de diagnóstico; revisar vida útil de objetos e buffers. Não trocar biblioteca isolada.
2. Extrair controlador de reprodução em classe sem widgets e criar testes de estado; manter comportamento atual.
3. Criar executável separado e IPC versionado, adaptar UI como cliente. Motor único como autoridade. Transferir mixagens, fixos, streaming, trilhas e checkpoints.
4. Integrar supervisor e instalador. Homologar fora do AR, sem substituir instalação operacional.

## Critérios de aceitação obrigatórios
- Fechar, matar e reabrir somente a interface enquanto toca; som e sequência preservados, UI reconecta sem duplicar playback.
- Simular falha do motor com UI viva; supervisor recupera sem confirmação, mede intervalo de silêncio e não repete indefinidamente item com falha.
- STOP manual seguido de reinício não dispara PLAY.
- Repetir transições MP3/WAV, mono/estéreo, crossfade, trilha em loop, botoneira, pré-escuta, streaming, fixos rígido/flexível e mudança de dispositivo; testar recursos destruídos e eventos atrasados.
- Atualizar grade/mapa e locuções enquanto toca, preservar NO AR e histórico; verificar A/B, locução sem letra conforme regra original e trilha por programa, sem alterar geração TTS.
- Testar perda de IPC, conexão duplicada, atualização antiga, fechamento e reinício Windows, mudança de dia, arquivos ausentes e rede indisponível.
- Teste contínuo inicial de 24h, idealmente 72h, monitorando memória, CPU, erros, transições e interrupções; não é garantia de ausência de falhas.
- Comparar com 1.0.15 e permitir rollback offline com backup de dados. Não promover sem homologação explícita.
