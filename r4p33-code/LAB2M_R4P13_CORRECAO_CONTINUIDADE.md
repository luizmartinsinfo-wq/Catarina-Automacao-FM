# Catarina Automacao FM - revisao R4P13 (codigo-fonte)

## Ocorrencia reproduzida por analise

No teste em que a ultima musica de 02/11 termina antes de 00:00, o Estudio pode
ficar em `Parado` com fila 0, embora os blocos de 03/11 ja aparecam no painel
"Proximos blocos TXT". A propria regra do alimentador bloqueava todo bloco cuja
data era diferente da data corrente, mesmo marcado como "NA SEQUENCIA".

## Correcoes preparadas

1. O alimentador agora atravessa a meia-noite para blocos nao fixos, respeitando
   a ordem MAPA/GRADE e mantendo a barreira de blocos marcados `!HH:MM`.
2. As chaves de bloco executado passam a usar a data do agendamento do bloco,
   impedindo que um bloco do dia seguinte, tocado antes de 00:00, seja repetido
   quando o relogio virar.
3. O player WASAPI marca uma espera de reabastecimento somente depois de um fim
   **natural** da fila. Quando a automacao encontra novos audios, ela tenta
   retomar. Parar Tudo, PAUSA e falhas da placa nao acionam essa retomada.
4. Ao selecionar uma linha do TXT futuro, a cor de selecao e o circulo sao
   atualizados imediatamente, sem reconstruir toda a lista ou mover a rolagem.
5. As confirmacoes de arrastar/mover um audio permanecem; a janela fotografada
   foi aberta durante tentativa manual de destravar uma fila vazia, nao e a
   causa do problema de continuidade.

## Testes

- Testes JavaScript: `node --test *.test.cjs`.
- Testes novos abrangem fim natural, reabastecimento, Parar Tudo e selecao
  visual sem remontar a fila.
- Testes Go adicionados para dia seguinte, nao duplicacao, barreira de horario
  exato e MAPA com arquivos ausentes antes da grade musical.
- **Pendente:** `go test ./...` e compilacao/ensaio no Windows real. O ambiente
  de edicao nao possui compilador Go/Qt; este codigo-fonte nao e um novo EXE.
- No Windows com Go 1.24+, o arquivo `GERAR_EXE_R4P13_WINDOWS.cmd` executa os
  testes e gera o motor executavel de 64 bits em `dist`. Para empacotar tambem
  a janela Qt, utilize `compilar-windows.cmd` com Qt 6 e CMake instalados.

## Ensaio de aceitacao no PC de testes da radio

1. Configure a grade em 02/11 para terminar antes de 00:00, com 03/11 `00:00`
   em modo sequencia, incluindo comerciais ausentes e musica valida.
2. Inicie a reproducao automatica e confirme que passa para as musicas do novo
   dia sem silencio nem clique em Iniciar.
3. Deixe rodar alem de 00:00 e confira que nenhum bloco antecipado repete.
4. Marque um bloco `!00:00` e confira que nao entra antes do horario.
5. Acione Parar Tudo e PAUSA em testes separados: nenhum deve religar sozinho.
6. Clique em um arquivo do bloco futuro: o destaque e o circulo devem mudar
   sem deslocar a tela e sem solicitar movimentacao.

Nao usar em transmissao ate testar a compilacao e a saida WASAPI em Windows.
