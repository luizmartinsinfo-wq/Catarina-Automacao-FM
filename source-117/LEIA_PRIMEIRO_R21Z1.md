# CATARINA AUTOMACAO FM R21Z1 — CODIGO-FONTE COMPLETO (R21Z CORRIGIDA)

## Iniciar no Windows 11
1. Extraia o ZIP **em nova pasta**, nao sobreponha a R21Z ou R21Y.
2. Execute **COMPILAR_E_ABRIR_R21Z1.bat**. A compilacao usa MSYS2/Qt6 ja instalado, sem downloads automaticos.
3. Para testar o motor, use saida AR **isolada fisicamente do transmissor** ate homologacao.
4. Se a compilacao do Windows falhar, envie `COMPILACAO_WINDOWS_LOG.txt`.

Este ZIP inclui **codigo-fonte**, testes e compiladores locais; **nao** e um EXE previamente compilado. A interface Qt6/Windows ainda precisa ser compilada e testada no computador da radio. Os testes do nucleo C++ no ambiente de preparo passaram: 53/53.

## Corrigido com base no LOG do Windows de 22/11/2026
- `src/ui/mainwindow.cpp`, mensagem da Hora Certa/PAUSA: concatenação de textos agora começa em `QString`, corrigindo o erro `const char* + const char[]` na linha 3581 da R21Z.
- `src/ui/mainwindow.cpp`, `updateRds`: `timeline_.current()` retorna `std::optional<Item>`. O valor é guardado num `currentSnapshot` com vida útil correta e convertido em ponteiro somente para a função `publishMusic`, corrigindo o erro na linha 4691.
- Identidade R21Z1, cache de compilação próprio, e migração prioritária dos dados/ajustes da R21Z e da R21Y, quando existirem.
- Mantidos Hora Certa, RDS, backups e demais funcionalidades da R21Z. A compilação da GUI Qt6 deve ser confirmada no Windows.

## Biblioteca e Acervo
- Secoes pela ORGANIZACAO cadastrada: COMANDOS, HORA CERTA, MUSICAS, VINHETAS, etc., em A-Z.
- Pastas em A-Z somente dentro de cada grupo; espacos verticais compactos.
- Cadastro incremental de novos audios nas pastas do Acervo (30 s) sem perder codigos existentes.
- Botoneira com onda real e tratamento de decodificacao; consultar testes Windows.

## Hora Certa por voz
- Cadastre **Hora Certa (Carlos)** e **Hora Certa (Julia)** no Acervo com organizacao HORA CERTA.
- Cada pasta recebe seu proprio codigo (ex.: `HC_CARLOS`, `HC_JULIA`).
- Gravacoes separadas: `HORA_00.mp3` a `HORA_23.mp3`, `MIN_01.mp3` a `MIN_59.mp3` e (opcionais) `MIN_00.mp3`, `FR_MANHA_01.mp3`, `FR_TARDE_01.mp3`, `FR_NOITE_01.mp3` etc.
- Escreva o codigo de pasta no TXT da grade ou arraste a pasta da Biblioteca. Comando geral `HORA_CERTA` sorteia a voz completa.
- Relogio real do Windows avaliado quando o comando entra no ar; sem frase toca so a hora; em hora cheia `MIN_00` e opcional. Se faltar HORA_XX ou MIN_XX (minuto diferente de zero), o comando registra pendencia e **nao anuncia horario errado**.
- Os audios escolhidos pertencem todos a uma unica pasta/voz, sem misturar locutores.

## RDS — registro continuo, local e sem edicao de JSON
- Pasta na raiz do executavel: `RDS/RDS.txt` (criada automaticamente).
- Em **AJUSTES > RDS**, edite a **Frase para intervalos / sem musica**. Valor inicial: `Catarina FM 87.9 - A rádio da nossa terra`.
- Quando uma musica esta efetivamente no AR, o arquivo e atualizado com **Artista – Musica** (com base no titulo cadastrado; use `Artista - Musica.mp3` para obter ambas as partes).
- Comercial, vinheta, trilha, Hora Certa, pausas, leitura e programa parado usam a frase personalizada.
- Mudanca do texto somente quando muda o valor; gravacao UTF-8 em uma linha (ate 180 caracteres), com troca atomica via QSaveFile. Verificacao periodica de 1 segundo e sincronizacao no inicio de cada cue do mixer.
- O RDS **nao** muda o JSON da playlist, nao insere blocos e nao interfere no motor AR. Em caso de erro de acesso/permissoes, retorna a tentar publicar no proximo ciclo.
- O backup agora inclui a pasta RDS, alem de dados operacionais e ajustes.

## TXT GRADE de cada data
- Arquivo editavel: `GRADE/dd-mm-aaaa.txt` na mesma pasta dos modelos semanais, sem subpastas nem prefixos.
- O modelo GRADE e MAPA nao e alterado.
- Reconhece codigos, nomes exatos e codigos de pastas. Alteracoes observadas a cada 30 segundos (configuravel), aplicadas apenas a programacao futura; protege historico e o NO AR.
- Catarina Maker usara JSON em modo **somente consulta**, quando sua integracao futura for implementada; o Maker ainda nao faz parte deste executavel.

## Seguranca e sistema
- STOP AR do operador exige confirmacao. Encerramento da janela exige confirmacao e explica que fechara o audio.
- `AJUSTES > Sistema e Backup`: copia verificada SHA-256 de cadastros, GRADE, MAPA, RDS, JSON operacional e QSettings em INI; nao duplica MP3/WAV.
- `ATUALIZAR INTERFACE` conserva o motor de audio ativo. **Reiniciar o executavel inteiro sem interrupcao de audio ainda nao foi implementado** — exigira motor externo persistente.
- Inicie sempre com backup e teste em placa AR isolada; o ambiente de preparo nao tem Qt6, portanto nao foi possivel compilar/testar o executavel Windows aqui.
