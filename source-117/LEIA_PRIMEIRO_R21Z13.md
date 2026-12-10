# CATARINA AUTOMACAO FM — R21Z13

Correcoes do teste Windows da R21Z12:

- ITEM PENDENTE - NAO EXECUTAR vale ZERO segundos no calculo de tempo; nao interrompe os horarios seguintes. NAO e reproduzido.
- Restaurar bloco futuro pelo TXT nao passa pela conciliacao automatica, substitui a lista do UNICO bloco selecionado apos confirmacao e backup operacional.
- Se o TXT contem nomes ambiguos/ausentes, a restauracao avisa a quantidade e pode manter entradas PENDENTES (0s, sem tocar) com confirmacao explicita; nao seleciona arquivos errados automaticamente.
- NO AR, blocos iniciados e historico continuam protegidos.
- Dados de origem/baselines sao atualizados apos restauracao, evitando mesclagem legada na proxima leitura.
- Adicionado teste em Debug/Release do bloco duplicado e PENDENTE entre faixas.

Para compilar no Windows: executar GERAR_EXE_WINDOWS.bat dentro da pasta extraida. Compilacao Qt6 precisa ser validada no Windows. Testar AR isolada do transmissor.
