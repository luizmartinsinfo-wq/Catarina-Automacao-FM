# CATARINA AUTOMAÇÃO FM — R21F GRADE VISUAL MODERNA

## Mudanças exclusivamente visuais

- Tabela da playlist apresenta apenas TEMPO (duração), NOME DO ARQUIVO e ESTADO.
- Remove o cabeçalho horizontal da tabela.
- Os metadados internos de identificador do item e bloco permanecem na primeira célula (Qt::UserRole) e continuam alimentando o arrastar/soltar, menu de contexto, marcadores, seleção e centralização.
- Blocos musicais/comerciais e blocos FIXOS continuam como linhas coloridas separando a sequência, ocupando toda a largura.
- Cartão laranja **NO AR** com nome, contador regressivo e progresso.
- Cartão verde **PRÓXIMO** com nome e tempo do próximo áudio.
- O horário estimado continua no tooltip e nos cálculos da playlist; não ocupa mais uma coluna.
- QSettings e dados da R21E são copiados para a R21F, sem sobrescrever a base.

## Teste no Windows 11

1. Extraia esta R21F em uma pasta nova (sem misturar com a R21E).
2. Execute `COMPILAR_E_ABRIR_R21F.bat` (MSYS2/Qt6 já instalados).
3. Confira o título R21F e os dois cartões em cima da lista da Grade.
4. Confira que os itens da tabela mostram duração, nome e estado; nenhuma coluna extra e nenhum cabeçalho técnico.
5. Execute uma música com a saída AR isolada e confira nome, contador e barra do cartão NO AR.
6. Confirme que o cartão PRÓXIMO atualiza ao avançar; confira pausas, blocos de MAPA, FIXO e TRILHA em loop.
7. Arraste uma música, uma pasta e uma PAUSA para posições diferentes; verifique seleção, menu direito, dois cliques e atualização da programação.
8. Abra os ajustes e a biblioteca; confira que a R21E foi preservada.
9. Abra e feche esta versão, confirmando que a grade e configurações foram importadas por cópia e continuam salvas.

## Escopo

Não altera o motor, o algoritmo de mixagem, os marcadores, a leitura TXT ou a funcionalidade dos comandos de áudio. A transição manual de fade no botão PRÓXIMO fica reservada para outra revisão, com validação do motor.

**Limitação dos testes deste pacote:** os 44 testes de núcleo C++ passam em Linux. A interface Qt6 não é compilável nesta máquina por ausência de Qt Widgets/Multimedia e deve ser validada no Windows.
