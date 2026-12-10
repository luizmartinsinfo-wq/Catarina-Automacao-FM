# Catarina Automacao FM 1.0.4 - candidato de manutencao

Base: fonte 1.0.3 mais o hotfix clockItems usado na compilacao publicada.

- Sincronizacao automatica de uma playlist existente: leitura, digest e preparacao TXT em QtConcurrent, sem acessar objetos da interface no worker. Apenas uma leitura em andamento. Resultado descartado se a configuracao/data ou assinatura esperada mudar. Duas observacoes da fonte e verificacao apos preparar. Mesclagem e persistencia usam a playlist/cursor atuais. Quando o espelho legado esta ocupado, a aplicacao automatica e adiada, nao espera pelo flush.
- O caminho manual e a preparacao da primeira grade continuam legados. A mesclagem final, backups e persistencia continuam na interface; nao afirmar que todos os bloqueios foram eliminados.
- Cache visual: nova duracao invalida apenas ocorrencias afetadas, preservando marcadores e perfis de arquivos nao alterados. Cache da classificacao de fala no forecast. Nenhuma modificacao no motor AR, mixagem ou propriedades de audio.
- Biblioteca: nomes de pastas e bancos sem reticencias, com quebra de linha e altura calculada. Cadastro: coluna de nome ampliada, codigo/situacao reduzidos, caminho mantido no tooltip e no registro.
- Monitor identifica a versao 1.0.4 e registra PERF_TXT_WORKER separadamente.
- Mantidos os formatos e nomes das configuracoes existentes. O motor de audio ainda NAO e independente. Cadastro de pastas/codigos ainda NAO e um processo separado.

Validacao realizada: 12 testes de regressao do nucleo C++ (CATARINA_BUILD_GUI=OFF) aprovados em Linux. Nao houve compilacao ou teste da GUI Qt neste ambiente; homologar no Windows, fora do AR. Backup dos dados antes de atualizar. Conferir troca de codigo/pasta, sincronizacao em reproducao, mudancas simultaneas, virada de dia e duracoes. O instalador ainda nao foi gerado.
