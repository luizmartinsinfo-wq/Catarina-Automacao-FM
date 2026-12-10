# CATARINA REV6.14.4 — Playlist rápida

Base: REV6.14.3. Sem mudança do schema 5 do manifesto e sem alterações no motor de áudio.

## Diagnóstico de campo (04/12/2026)
No histórico enviado, 34 salvamentos com contadores incrementais: média total 276,68 ms, preparação 173,06 ms, verificação 49,97 ms, escrita 41,91 ms. Todos registram 1 dia gravado e 17 reutilizados.

## Alterações
- Cache de preparação por dia, com comparação exata dos blocos, itens em ordem, proteções manual/selado e baselines TXT. Mudanças invalidam o dia correspondente. Cache limitado (8.000 blocos, 40.000 itens, 32 MiB estimados dos dados C++ de bloco/item, 60.000 assinaturas de origem e máximo 12.000 por dia); acima dos limites prepara normalmente, sem reutilizar o cache. A memória Qt é adicional; medir no Windows.
- Validação global de IDs sem copiar strings; identificadores ASCII não fazem conversão UTF-8/Qt/UTF-8. Identificadores não ASCII continuam validados pela conversão completa.
- Repassa os arrays diários ao worker do espelho legado, que reúne os blocos fora da UI. A publicação oficial permanece síncrona, atômica e com lock, verificação SHA-256 de todos os dias anteriores, conflito de geração e backup anterior. Nenhuma verificação de disco foi desativada.
- Novos campos no PERF_GRADE: dias_preparados, dias_cache. Primeira edição aquece o cache; em edições seguintes de um dia espera-se 1 preparado/17 cache se dentro dos limites e os demais dias intactos. Não confundir com dias_gravados/reutilizados.

## Testes
5 testes C++ selecionados aprovados (veja RESULTADO_TESTES_REV6_14_4.txt). Os testes Qt existentes do repositório e do espelho foram ampliados e continuam incluídos no BAT, mas não foram executados aqui (Qt indisponível). Não há EXE nem instalador nesta entrega. Desempenho completo e picos pontuais da interface ainda precisam de medição; não há garantia de 50 ms.

## Instalação/teste
1. Backup integral dos dados, inclusive AppData e programacao_diaria. Preserve o EXE 6.14.3. Extraia a nova revisão em pasta separada.
2. Compile via GERAR_EXE_WINDOWS.bat. Os scripts executam testes selecionados no Windows.
3. Valide em ambiente de teste antes de usar no ar. Abra e faça duas ou mais edições consecutivas; confira ordem, sincronização, reinício, bloqueio NO AR e reprodução. Compare o Monitor e PERF_GRADE com a revisão anterior. Use backup se precisar reverter dados; esta revisão mantém o schema da 6.14.3.
4. Atenção aos picos superiores a 2 s: a causa não foi confirmada nem resolvida nesta revisão. Teste operação contínua antes de homologar.
