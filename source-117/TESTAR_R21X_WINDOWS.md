# R21X — Roteiro de validação no Windows

**Não conectar a saída AR ao transmissor durante os primeiros testes.**

## Estúdio
- [ ] Barra Iniciar/Pausar/Próximo/Stop aparece apenas acima da Playlist.
- [ ] Biblioteca e Botoneira sobem, ocupando toda a altura liberada à direita.
- [ ] Arrastar as divisórias mantém os três módulos ajustáveis.
- [ ] Em Playlist muito estreita (até 160 px), a barra de comandos rola horizontalmente sem esconder funções.
- [ ] Layout, preferências da barra e centralização T continuam após fechar e reabrir.

## Mini Playlist
- [ ] Abrir TXT, conferir cartões ENTRADA/TRILHA/SAÍDA numa faixa e trocar cada áudio por clique.
- [ ] Nome de arquivo e duração aparecem; maximizar e restaurar janela.
- [ ] A− diminui a fonte e A+ aumenta; tamanho salvo após reabrir.
- [ ] Usar LIDO/ENCERRAR, ouvir a vinheta final COMPLETA e confirmar retorno ao próximo áudio.
- [ ] No retorno, AGORA e PRÓXIMO mostram imediatamente os arquivos corretos.
- [ ] PARAR/RETOMAR TRILHA não dispara PRÓXIMO e mantém o TXT aberto.
- [ ] Fechar com X durante leitura exige confirmação e **não** avança a GRADE incorretamente.

## Botoneira
- [ ] As três abas mantêm seus nomes e botões cadastrados da R21W.
- [ ] Controles +ÁUDIO, ✎, COLUNAS e PARAR aparecem juntos **no rodapé**.
- [ ] Com 1 coluna o cartão preenche toda a largura; com 2, ocupa meia largura.
- [ ] Título completo legível até duas linhas, ícone, duração, saída e sequência final visíveis.
- [ ] Forma de onda REAL aparece após análise; progresso preenche o cartão da esquerda para a direita.
- [ ] Troca de áudio, reorganização por arraste e edição por clique direito funcionam.
- [ ] Testar somente com AR isolado a sequência botão→botão e botão→GRADE; não duplicar áudio.
- [ ] Atalhos de teclado por aba continuam válidos e não conflitam com T / Delete.

## Regressão R21W
- [ ] TRILHA tem horário previsto de chegada e é tratada como parada manual.
- [ ] PAUSA depois de TRILHA não recebe horário fictício sem comando manual.
- [ ] MIX, centralizar, FIXO e proteção dos áudios em execução não mudaram.
