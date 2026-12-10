# REV6.13.12 — Acervo e botoneira
Base: REV6.13.11.
- Acervo: barra de comandos usa a mesma aparência, altura e tamanho configurável dos comandos da playlist. Home, duração, play, stop, refrão e inclusão continuam independentes do AR. Pesquisa no rodapé; barra de avanço da pré-escuta permanece acima.
- Botoneira: onda real inteiramente em área livre, sem retângulos opacos por cima; saída, ação e tempo na base. Mantidos cache, ações e roteamento.
- Playlist: busca da posição NO AR encerra assim que encontra a ocorrência; renderização percorre somente o intervalo visível da janela carregada. Pré-escuta evita repetir atualizações de título e tempo idênticos.
- Sem alteração de motor de áudio, regras de sorteio, salvamento transacional ou proteção da edição/seleção da REV6.13.11. Não inclui vinhetas pontes.
- Compile pelo GERAR_EXE_WINDOWS.bat. Os 7 testes selecionados do núcleo passaram no Linux. Interface Qt e ganho de desempenho real dependem de validação no Windows. Teste fora do ar antes da implantação.
