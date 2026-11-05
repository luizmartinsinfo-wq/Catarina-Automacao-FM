# Catarina FM 1.13.20 — LAB 2J: antecipação do automático com fila vazia

## Problema observado

Na interface atual (Chrome/Edge), com WASAPI OFICIAL, `AUTO` ligado e
`Selecionar áudios automaticamente quando a fila acabar` habilitado, a
programação esperava o fim físico da música para fazer `/api/take`, sortear
do acervo e decodificar a próxima. Com a GRADE vazia, isso podia produzir
uma pausa entre músicas mesmo quando o áudio anterior tocou normalmente.

## Alteração isolada

- A janela consulta o progresso real do mixer e antecipa o `TAKE` para a
  faixa final de até 35 segundos. O motor reserva PCM com o mesmo mecanismo
  de transição já usado para entradas que estavam na grade.
- A API recebe a intenção `autoEmpty=true` somente junto de `allowOverlap`,
  com saída oficial WASAPI e sem identidade de entrada programada.
- O Go confirma que o WASAPI continua ativo, não está pausado e não tem
  reserva prévia, que a fila segue vazia e que `AutoFill` continua ativo.
- A agenda GRADE/MAPA/horários tem prioridade. Se houver bloco previsto
  antes ou até 10 segundos após o término, a antecipação é recusada e o
  funcionamento normal fica preservado.
- Cada faixa física provoca no máximo uma tentativa de antecipação com a
  fila vazia. Um erro não vira dezenas de requisições por segundo.
- Sem `AutoFill`, ou com música já cadastrada na fila, a lógica anterior
  permanece em vigor.

## Limites

- Esta otimização é do motor OFICIAL WASAPI controlado pela interface atual.
  Não modifica as rotas WebAudio ou a continuidade Qt LAB.
- Uma vinheta extremamente curta ou um arquivo armazenado em unidade lenta
  ainda pode terminar antes da decodificação: não há garantia de 24/7.
- O LAB 2J reutiliza somente as pastas de dados de laboratório LAB2I para
  facilitar a continuidade do teste. Não abre a base de produção.
- O executável LAB 2I anterior permanece intacto. **Esta entrega contém
  apenas código-fonte; nenhum EXE novo foi gerado.**

## Verificação

- Testes unitários: condições de fila vazia, identidade, PAUSA, prioridade
  MAPA, relógio físico e tentativa única.
- Testes do frontend: antecipação, AutoFill desligado e erro 409.
- Testes completos Go/JavaScript antes da entrega.
