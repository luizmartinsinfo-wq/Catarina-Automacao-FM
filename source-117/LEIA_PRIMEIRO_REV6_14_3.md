# REV6.14.3 — Salvamento incremental (candidata a homologacao)

Base integral REV6.14.2. Sem alteracoes no motor de audio, TTS, carimbos ou interface operacional. O manifesto usa schema 5: dias nao alterados referenciam seus JSONs imutaveis anteriores; apenas dias alterados sao escritos. A verificacao SHA-256 dos dias referenciados, o bloqueio entre processos e o commit atomico permanecem. O espelho legado continua no worker. Salvamento oficial ainda sincrono; nao ha garantia de resposta inferior a 50 ms.

## Instalar com seguranca
1. Preserve o executavel e a pasta de dados da versao em uso. Use o backup interno e guarde-o fora da pasta de instalacao antes de iniciar a nova versao. Nao execute duas instancias sobre os mesmos dados.
2. Extraia o pacote em uma pasta separada, execute GERAR_EXE_WINDOWS.bat. O BAT compila o programa Qt, supervisor, restaurador e testes selecionados, inclusive migracao/backup; somente publica o EXE depois dos testes. Se falhar, mantenha a versao anterior e envie COMPILACAO_WINDOWS_LOG.txt.
3. Antes do AR, valide com a saida de audio isolada: arraste, exclua, inclua itens; teste GRADE/MAPA, sincronizacao TXT, feche e reabra; confira ordem, marcadores e historico. Confira transicoes e saidas reais. Nao use a nova revisao ao vivo sem essa verificacao.
4. Envie o Monitor de Desempenho e linhas PERF_GRADE SALVAR, agora com dias_gravados e dias_reutilizados. Uma edicao em um dia deve normalmente gravar 1 dia e reutilizar os demais. Medir no Windows e necessario.

## Compatibilidade e reversao
O novo programa le schemas 3, 4 e 5. Executaveis anteriores nao leem schema 5. Nao basta trocar o EXE para voltar. Restaure o backup anterior completo com o aplicativo fechado; edicoes posteriores a esse backup podem ser perdidas. A primeira migracao tambem conserva manifest.pre_rev6143.json e os respectivos arquivos diarios no diretorio programacao_diaria, como copia adicional. Nao apague nem renomeie geracoes manualmente. Nao altere manualmente o manifesto oficial.

## Validacao nesta entrega
Linux, C++ sem Qt: 102/102 testes CTest aprovados. Qt/Windows indisponivel no ambiente; testes Qt de repositorio/backup foram ampliados, mas nao executados aqui. Nao ha EXE nem instalador pre-compilado. Validacao do AR em 24 horas e medicao de latencia real continuam pendentes.
