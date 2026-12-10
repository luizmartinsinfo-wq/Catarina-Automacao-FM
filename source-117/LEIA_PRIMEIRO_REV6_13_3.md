# REV6.13.3 — GRADE/MAPA PERFORMANCE
Base: REV6.13.2 (monitor e protecao de saidas).

- Valida a programacao diaria por IDs em tabela hash, sem copiar blocos e itens para separar os dias durante o commit.
- Reutiliza o JSON canonico de cada dia para gravar a geracao; JSON compacto no oficial e no espelho. Schema 4, hashes, manifesto publicado por ultimo, bloqueio e verificacao integral da geracao anterior preservados.
- Mantem a alocacao das linhas da playlist, limpa celulas esparsas e spans e substitui as celulas. Ainda reconstroi conteudo e cartoes; nao e uma atualizacao granular completa.
- Nenhuma alteracao no motor de audio, vinhetas, botoneira ou protecao AR. Sem insercao automatica de vinhetas pontes.
- Compilacao local: GERAR_EXE_WINDOWS.bat. Novo teste Qt de round-trip do repositorio, edicao, conflitos e adulteracao incluido no gate de compilacao.
- GitHub: branch isolada qt6-rev6-13-3, workflow .github/workflows/catarina-qt6-windows.yml. Enviar este ZIP sem renomear para a raiz da branch para disparar o build.
- Cinco testes de nucleo executados no Linux; Qt e compilacao Windows ainda nao executados. Sem medicao real da latencia. A gravacao continua sincrona para preservar a garantia de salvamento antes de aplicar a edicao.

Teste fora do ar: arraste entre GRADE/MAPA, exclua e insira, confira selecao, historico, cartoes AGORA/PROXIMO e transicoes. Copie o diagnostico do monitor e os registros PERF_GRADE, para separar custo de salvamento, fila e tabela.
