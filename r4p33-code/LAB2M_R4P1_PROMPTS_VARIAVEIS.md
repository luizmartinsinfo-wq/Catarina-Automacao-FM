# Catarina Automação FM · LAB 2M-R4P1 · Código-fonte

- O gerador de prompts por programa não fica mais fixo em 6 entradas.
- Em **Locutor Inteligente → Prompts por programa**, informe o nome e a **quantidade de entradas (1 a 100)**.
- Cada prompt recebe código único e posição; os textos podem ser alterados individualmente.
- Programas de 6 entradas mantêm os mesmos seis exemplos anteriores. Programas menores ajustam a abertura e o encerramento; programas maiores criam novas posições editáveis.
- A API aceita `count`; clientes antigos que omitem esse campo continuam recebendo 6 entradas.
- Há um limite compartilhado de 100 prompts cadastrados, respeitando o limite já existente.
- Nenhuma alteração foi feita nos comerciais ou na continuidade da virada do dia; estes permanecem na fila de melhorias da futura R5.
- A versão R4 original foi preservada. Nenhum EXE foi criado.
