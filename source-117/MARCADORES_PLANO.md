# Contrato de marcadores e transicoes — preparado na V0.10

Os marcadores terao identidade ligada ao registro do acervo, nunca a um caminho ou nome de arquivo. Isso permite mover o MP3 para outra pasta sem perder a configuracao.

Campos inicialmente validados no nucleo C++:
- Inicio util (milissegundos).
- Final util OPCIONAL: ausente significa reproduzir o audio ate o fim. Nao aplicar corte automatico agressivo.
- Ponto de transicao (milissegundos), obrigatoriamente na area util.

Transicoes **planejadas, ainda nao executadas**:
- Musica -> Musica: crossfade configuravel (inicialmente 2s), requer dois decks simultaneos.
- Musica -> Vinheta/comercial: entrada seca, com saida controlada do audio anterior.
- Proximo manual: fade-out configuravel.
- Silencio e final util: analisador em segundo plano com revisao manual, sem cortar finais indevidamente.
- Duracoes uteis e sobreposicoes devem alimentar estimativas e respeitar o FIXO.

Requisitos de implementacao antes de colocar no AR: editor de forma de onda com zoom e pre-escuta no cursor, persistencia atomica dos marcadores, cobertura de testes com varios formatos e frequencias, medicao de picos/clipping, comportamento com dispositivos desconectados e teste prolongado de mais de 24 horas.

Na V0.10 so existe a validacao do contrato (arquivo `src/core/audio_markers.*`) e testes, **nenhum corte, mixagem ou fade novo foi ativado**.
