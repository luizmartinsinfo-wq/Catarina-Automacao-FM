# REV6.13.6A — Correção de vinhetas por nome

Base: REV6.13.6. Na GRADE, nomes explícitos de vinhetas com ou sem colchetes podem encontrar cópias em VHT e VP/PONTES. Se houver um único candidato VHT e todas as demais cópias estiverem nas pastas VP/PONTES com o mesmo nome, assinatura e conteúdo binário, o resolvedor seleciona VHT. A assinatura de VHT também é verificada no arquivo físico. Divergências permanecem AMBIGUO. Códigos explícitos, sorteios e MAPA não foram alterados. As consultas de existência no disco são feitas somente para nomes correspondentes.

Testes Linux sem Qt: 6/6 (VinhetasNomesRev6136A, GradeNomesVirgulasR21Z5, SyncProximoNoMesmoBlocoR21Z8, VinhetasRecadastradasRev6126, VinhetasMapaRev6127, MusicRulesRev6136). Interface Qt e operação real no Windows não validadas.

Compile em uma pasta separada com GERAR_EXE_WINDOWS.bat. Faça backup e teste fora do ar. Atualize a GRADE com reprodução parada. Não apague os cadastros nem os sorteios.
