# Catarina Automação FM — R4P7: VU da GRADE acompanha o fade

Correção pontual do medidor de áudio demonstrada nos vídeos do Estúdio.

- No motor **WASAPI**, o VU individual **GRADE** usava o PCM antes do volume.
  Ao clicar em **FADE GRADE**, o som diminuía, mas o VU continuava se
  movimentando como se ainda estivesse no volume original.
- Agora o VU GRADE representa o sinal após seu **fader, MUTE e fade gradual**,
  inclusive durante os segundos da transição.
- O canal **AR** permanece independente: se AR for reduzido a 0%, o VU da
  GRADE pode continuar mostrando o sinal, porque ele ainda existe antes da
  saída principal. Isso está correto.
- Os medidores de **BOTÕES**, **PRÉ-ESCUTA** e **VOZ/TTS** não foram alterados.
- O medidor estéreo superior permanece associado ao sinal da saída AR.
- Não houve modificação da sequência da grade, dos cadastros ou do mecanismo
  de reprodução; apenas da leitura visual do VU da GRADE.

R4P6 e todas as anteriores continuam intactas. Esta revisão tem testes
específicos para fade em andamento, fade completo, ajuste de volume, MUTE e
independência de AR. Nenhum EXE é gerado sem autorização do Luiz.
