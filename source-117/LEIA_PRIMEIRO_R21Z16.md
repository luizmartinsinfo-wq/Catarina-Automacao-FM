# CATARINA AUTOMACAO FM — R21Z16 | PROGRAMACAO INTELIGENTE E HORA CERTA MIXADA

## Base preservada

Codigo integral da R21Z15, incluindo reconciliacao do TXT de 22/11/2026 (bloco 12h25, 11 itens e vinhetas repetidas), desfazer bloco da R21Z14, historico, protecao do NO AR e comandos da grade. Os dados da R21Z15 nao sao sobrescritos. Esta R21Z16 usa nome proprio de aplicativo, pasta de dados propria, cache de compilacao separado e EXE identificado diferente.

**ESTE ZIP E CODIGO-FONTE, NAO E EXECUTAVEL PRONTO.**

## 1 — Programacao da Radio

Ajustes > Programacao da Radio: cadastrar nome e codigo (AC, BD87, CM, TOP10, etc.), horario, dias da semana, pasta de trilhas BG, volume, reducao do ducking, pausa minima da voz, ataque, recuperacao, introducao e encerramento, voz da Hora Certa. Permite horarios atravessando a meia-noite. Dois programas ativos nao podem ocupar o mesmo horario/dia. A identidade e determinada pelo horario PROGRAMADO DO BLOCO, jamais apenas pelo relogio atual: atrasos nao trocam as trilhas.

BG das locucoes: trilha sorteada da pasta do programa, volume inicial -20 dB, ducking dinamico, entrada e saida de 2 s. A trilha nao vira item da playlist. O detector analisa voz com QT Multimedia; se nao puder analisar, mantem BG reduzido por seguranca. Ajustar outros valores em cada programa.

## 2 — Locucoes e TTS por nome do MP3

Pasta de LOCUCOES AUTOMATICAS monitorada periodicamente. Nome DDMMHHMMA.mp3 (ex.: 22111500A.mp3) insere a voz como primeiro item do bloco musical das 15h00 de 22/11; DDMMHHMMB.mp3 insere como ultimo item. Tambem aceita extensoes suportadas e um sufixo descritivo separado por _ ou -. O ano NAO e exigido nem bloqueado automaticamente; o operador e responsavel por retirar arquivos antigos. Dois candidatos para a mesma posicao sao recusados, sem escolha aleatoria. Nao mexe no bloco NO AR ou historico. Insercao idempotente por caminho do arquivo/data, salva na timeline. Nao altera TXT de origem.

Arquivos gravados e arquivos produzidos pelo TTS usam a mesma regra se colocados nessa pasta. Nao modifica o projeto independente Catarina Estudio TTS.

## 3 — Hora Certa: escolha de voz por programa e marcadores

O comando `HORA_CERTA` identifica primeiro o programa do horario PROGRAMADO do bloco. Se ele tiver codigo de voz no cadastro, o Catarina usa o pacote dessa voz no Acervo. Se o comando da grade ja indicar uma voz especifica, continua respeitando a escolha explicita. A hora e os minutos continuam obtidos do RELOGIO REAL do computador quando o comando comeca (nao do horario previsto no TXT).

**Marcadores e sinal sonoro da vinheta:**

1. No Acervo, mantenha a pasta da voz classificada como HORA_CERTA e os arquivos `FR_MANHA*`, `FR_TARDE*` e/ou `FR_NOITE*` (frase/vinheta de abertura, opcionais), `HORA_XX` e `MIN_YY`.
2. Abra o Catarina Marcadores do arquivo de abertura e marque INICIO UTIL e FINAL UTIL para eliminar silencios gravados. Em MIX SAIDA, marque o PONTO ONDE DEVE ENTRAR A VOZ DA HORA, por exemplo sobre o sinal sonoro apos "Confira a hora certa".
3. Ajuste INICIO UTIL/FINAL UTIL de `HORA_XX` e `MIN_YY`. Opcionalmente, MIX SAIDA na hora permite antecipar a entrada do minuto sem cortar palavras. Evite sobrepor trechos falados indevidamente.
4. A R21Z16 carrega FR/HORA/MIN em decks pre-carregados, usa as janelas uteis e inicia o proximo no MIX SAIDA do anterior. Sem marcadores, respeita os arquivos integrais e faz a sequencia sem sobreposicao arbitraria.
5. Se o proximo item do MESMO bloco for musica ou vinheta normal (sem PAUSA/TXT/FIXO), ele tambem e pre-carregado para uma passagem direta no final. O MIX SAIDA do ultimo trecho da Hora Certa define a sobreposicao com essa proxima faixa. A timeline so avanca para a faixa seguinte no instante em que o audio dela realmente e disparado. Se houver barreira de programacao ou outro bloco, usa a transicao segura tradicional.
6. Em caso de arquivo ausente ou problema no marcador, o registro de ocorrencias informa o erro. O sistema nunca busca trecho de outra voz para preencher uma lacuna. O comando continua sendo UM UNICO ITEM da GRADE.

**ATENCAO:** nao existe uma marcacao independente chamada "PONTO DA HORA": nesta versao, o campo MIX SAIDA do Catarina Marcadores cumpre essa funcao no audio de abertura. A pre-carga reduz a possibilidade de espacos, mas a ausencia absoluta de silencio e a precisao do encaixe em milissegundos DEVEM ser validadas na placa de som/codec do Windows antes de uso oficial.

## 4 — Testes realizados e limitacoes

- 68 de 68 testes automatizados do nucleo C++ aprovados (Linux, CMake, sem Qt6 GUI).
- Regressao nova: frase com MIX SAIDA sobre sinal, fala HORA, fala MIN, marcas de inicio/final util, saida sem marcador e rejeicao de marca fora da janela.
- Integracao da interface, captura dos marcadores reais do Acervo e playback em Qt6/Windows NAO foram compilados nem testados neste ambiente. O codigo exige compilacao no Windows e teste de audio com a SAIDA AR ISOLADA DO TRANSMISSOR.
- Nao foram gerados EXE, instaladores ou DLLs nesta entrega.

## 5 — Compilacao e prova de fogo

1. Extrair o ZIP em uma pasta NOVA, preservando a R21Z15 em uso.
2. Depois de autorizar compilar localmente, executar `GERAR_EXE_WINDOWS.bat` (exige MSYS2 + Qt6 ja instalados) e conferir `COMPILACAO_WINDOWS_LOG.txt`. Arquivo identificado, se a compilacao concluir: `CatarinaFM_R21Z16_PROGRAMACAO_BG_HORACERTA.exe`.
3. Com AR isolado, cadastrar o Acorda Catarina (05:00-08:00) e o Chega Mais em seus horarios, cada um com sua pasta BG e voz.
4. Salvar um `DDMMHHMMA.mp3` e um `DDMMHHMMB.mp3` numa pasta monitorada; conferir as posicoes na Playlist e a ausencia de duplicados apos nova varredura.
5. No Catarina Marcadores, marcar a vinheta `FR_TARDE` no sinal; conferir voz da hora sobre sinal, entrada de minutos, fim da ultima fala, proxima musica, mute, pausa, proximo manual e STOP. Testar bloco com FIXO e com PAUSA em separado.
6. Confirmar que a edicao da TXT R21Z15 continua trocando e inserindo vinhetas no bloco futuro sem duplicacoes.

Se houver erro na compilacao ou no audio, enviar log e relatorio de reproducao; NAO substituir a instalacao da radio sem a prova de fogo.
