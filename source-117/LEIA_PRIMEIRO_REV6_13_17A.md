# REV6.13.17A — Carimbo vinculado ao original
- Salvar marcadores prepara e ativa o cache privado automaticamente; não exportar WAV nem inserir duplicata no Acervo.
- Carimbo disponível para arquivos locais de áudio de todas as categorias. Mesmos volumes, fades e editor da REV6.13.17.
- GRADE/MAPA (direto e mixagem), pré-escuta comum e botoneira usam a versão preparada, mantendo caminho, código e histórico originais. A pré-escuta/geração de refrão permanece independente.
- Região roxa CARIMBO na onda NO AR baseada no arquivo efetivamente carregado. Edições não interrompem decks iniciados; próximos decks são recarregados.
- Cache privado CacheCarimbos; um arquivo ativo por original. Versões antigas não referenciadas são removidas após mudança ou na próxima abertura; versão em uso é preservada. Se cache ou assinatura inválida, usa original. Para reconstruir, abrir marcadores e salvar. Não apagar manualmente a pasta durante a transmissão.
- Limites anteriores da renderização mantidos: áudio base até 12 min (e limite de 40 milhões de frames), cada carimbo até 60 s; trecho deve caber no áudio. Marcadores de fim útil continuam prevalecendo.
- Testar fora do ar: aplicar/retirar carimbo, reabrir, tocar por GRADE com e sem mixagem, MAPA, pré-escuta e botoneira; confirmar histórico, onda e transição. Testar chamada no começo/meio/fim. Não se alterou o REFRÃO+.
- Seis testes core passaram no Linux. Teste Qt CarimboCacheRev617A incluído mas não executado; Qt 6.8/Multimedia indisponível neste ambiente. Não há EXE compilado nesta entrega.
