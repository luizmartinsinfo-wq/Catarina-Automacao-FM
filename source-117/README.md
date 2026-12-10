## R21U — Refinamentos visuais do Estúdio

Consulte `LEIA_PRIMEIRO_R21U.md`. Topo simplificado, marca centralizada, barra de comandos limpa e tempos completos na Playlist.

# CATARINA AUTOMAÇÃO FM R21G — GRADE APRIMORADA + PRÓXIMO SUAVE

**Base:** R21F validada visualmente pelo operador. Esta versão usa dados próprios e copia por leitura as configurações R21F/R21E sem sobrescrevê-las.

## Alterações da R21G
- Cartões AGORA e PRÓXIMO em cores únicas e maiores; ambos deixam de aparecer duplicados na tabela.
- Lista preservada com três colunas internas (duração, nome, estado), sem cabeçalho visível. Blocos comerciais MAPA em marrom, musicais GRADE em azul, faixas alternadas.
- Histórico anterior ao cursor em cinza, somente nome do arquivo, sem duração/estado; mantém IDs ocultos para seleção, consulta, marcadores e pré-escuta.
- `CENTRALIZAR (T)` rola à região dos futuros agora que AGORA vive apenas no cartão.
- No **PRÓXIMO manual**, o deck de saída faz fade-out de até **1,8 s** e o próximo começa em volume normal simultaneamente. O comportamento automático sem fade não é modificado.
- Trilha em loop: ao apertar PRÓXIMO, o programa prepara o próximo áudio e então faz a transição manual; a reprodução automática não atravessa o loop.
- Quando há PAUSA/TXT/FIXO ou fim, aplica fade-out no áudio antes de devolver à rotina operacional, sem atravessar barreiras.

## Windows
Extraia em uma pasta independente e execute `COMPILAR_E_ABRIR_R21G.bat`. Depois de compilar, o título deve mostrar **R21G**.

**VALIDAÇÃO OBRIGATÓRIA:** saída AR isolada do transmissor: testar música→vinheta, vinheta→comercial, trilha em loop→próximo, PAUSA e FIXO; conferir que somente o PRÓXIMO manual faz fade.

A interface Qt 6 não pode ser compilada neste ambiente Linux sem o SDK Qt 6; confira no Windows a compilação e o comportamento audível.

# CATARINA AUTOMAÇÃO FM R21F — GRADE VISUAL MODERNA

Use `COMPILAR_E_ABRIR_R21F.bat` no Windows.

Leia `VALIDAR_R21F_GRADE_VISUAL.md`. R21F parte da R21E aprovada, adicionando 2 cartões visuais grandes (NO AR e PRÓXIMO) e uma tabela enxuta com duração, nome e estado. O motor de áudio não foi alterado.

---

# CATARINA AUTOMAÇÃO FM R21E — NOVA CENTRAL DE CONFIGURAÇÕES

Para compilar no Windows: `COMPILAR_E_ABRIR_R21E.bat`.

Leia `VALIDAR_R21E_CONFIGURACOES.md`. Esta é a R21D completa com melhorias **somente de interface de ajustes e visibilidade por pasta**. A implementação do backup e do instalador foi reservada para uma versão futura.

---

# Catarina Automação FM — V0.17.0-R18

**LEITURA/TXT integrado à GRADE operacional real.**

## Comece aqui

Leia [`LEIA_PRIMEIRO_R18.md`](LEIA_PRIMEIRO_R18.md).

**Windows:** execute `COMPILAR_E_ABRIR_V0170_R18.bat` depois de extrair o ZIP.

- Cada TXT possui três áudios configuráveis: vinheta de entrada, trilha LOOP e vinheta de saída.
- Aba LEITURA dentro do painel de botões. Arraste TXT para a GRADE.
- Ao chegar na fila, a janela abre e a entrada toca na saída AR.
- LIDO / ENCERRAR toca a saída e avança a GRADE quando a vinheta termina.
- A janela abre sem pré-escuta para editar/configurar.
- Motor de mixagem GRADE/MAPA e playlist visual preservados desde a R17.

**Homologação:** núcleo C++ 40/40 aprovado; compile e teste o áudio do Qt no Windows em AR isolado.
