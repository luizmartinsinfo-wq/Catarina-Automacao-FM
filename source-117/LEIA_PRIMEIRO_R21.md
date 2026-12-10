# CATARINA AUTOMAÇÃO FM — R21B COMPLETA — BIBLIOTECA VISÍVEL + SELEÇÃO ÚNICA

## Correção da Biblioteca — 20/11/2026

Este é o **pacote integral R21B**, não um arquivo de substituição. A R21 anterior apresentava 2 defeitos relatados na operação:

1. **Mais de uma pasta ficava destacada:** como cada categoria é uma `QListWidget` independente, `SingleSelection` não era global. Agora um único controlador cancela imediatamente a seleção das outras faixas (inclusive COMANDOS) quando qualquer pasta é selecionada. Pastas novas começam sem marcação; um clique realça somente a pasta escolhida.
2. **Pasta aberta aparecia vazia apesar de permitir sorteio:** a enumeração de arquivos da biblioteca e a do sorteio foram reunidas na MESMA função `folderAudioFiles`, usando primeiramente o filtro do sorteio que já funcionava. A função também inclui áudios/TXT com atributos Oculto/Sistema que podem existir em diretórios importados do Windows. Os itens são carregados diretamente na lista, sem índices assíncronos, e a lista recalcula seu layout após ser mostrada. A contagem real aparece no rodapé; se não encontrar arquivos, exibe o caminho para diagnóstico.

**Ao compilar, confira no título da janela: `R21B | BIBLIOTECA VISÍVEL + SELEÇÃO ÚNICA`.**
O executável gerado tem nome diferente: `dist/CatarinaFM_R21B_BIBLIOTECA_VISIVEL.exe`, para não confundir com uma R21 antiga. A pasta de dados da R21 foi mantida: o cadastro de pastas, os ícones e a grade não precisam ser recriados.

### Verificação rápida no Windows 11

1. Extraia este ZIP **inteiro numa pasta nova** e rode `COMPILAR_E_ABRIR_R21.bat`.
2. Confira no título da janela que é **R21B** (não R21).
3. Clique em **MÚSICAS**, depois em **VINHETAS**: somente a segunda deve ficar destacada. Repita com outras categorias.
4. Dê dois cliques numa pasta com arquivos: a lista deve exibir os MP3/WAV/TXT. No rodapé aparecerá a contagem de arquivos da pasta.
5. Arraste uma pasta para a GRADE: o sorteio deve continuar inserindo um arquivo individual como antes.
6. Para evitar reprodução dupla, teste fora da saída AR oficial da rádio.

**Validação local:** o código da interface Qt 6 foi inspecionado, mas não pôde ser compilado ou aberto aqui porque este ambiente não possui Qt 6. A compilação completa e a conferência visual precisam ser feitas no Windows 11.

---

# CATARINA AUTOMAÇÃO FM — R21 COMPLETA — BIBLIOTECA PREMIUM

## R21 corrigida — 20/11/2026

Este pacote completo corrige a declaração de `onInsertFolder` em `PlaylistTable`, necessária para compilar o arrastar-e-soltar de pastas e seu sorteio na GRADE. A correção resolve os 2 erros de compilação apresentados no log `COMPILACAO_WINDOWS_LOG(9).txt`. A compilação completa da interface Qt 6 deve ser validada no Windows 11; os testes locais do núcleo não substituem essa validação.

## Ajuste da Biblioteca após testes visuais (20/11/2026)

- **Pastas sem seleção fictícia:** removida a caixa azul padrão de TODOS os cartões. Na raiz, aparecem apenas o ícone colorido e o nome. Um clique seleciona somente o cartão clicado e exibe o destaque; dois cliques abrem a pasta. As áreas vazias não aparecem selecionadas.
- **Arquivos visíveis ao abrir uma pasta:** A visualização usa lista direta e a mesma função de enumeração do sorteio, sem índice do `QFileSystemModel` nem proxy assíncrono.
- **Subpastas:** quando existirem, usam ícone de pasta e abrem com dois cliques. Os áudios continuam com seus ícones, menu direito e arrastar individual para a grade.
- **Sorteio preservado:** o mecanismo que já sorteia um áudio ao arrastar uma pasta para a GRADE permanece intacto. Nenhuma alteração no motor AR, na programação ou no cadastro das pastas.

### Verificação na rádio

1. Na raiz, conferir que **nenhuma pasta nasce com caixa azul**; clicar em uma pasta deve destacar só aquela.
2. Dar dois cliques em MÚSICAS ou COMERCIAIS; os arquivos da pasta devem aparecer.
3. Testar a pesquisa **dentro** da pasta e usar a casinha para voltar e pesquisar **em todas**.
4. Arrastar uma pasta para a GRADE e verificar o sorteio. Depois, arrastar um áudio individual e confirmar que foi o escolhido.
5. Abrir o menu direito sobre um áudio e testar pré-escuta/marcadores; Stop deve limpar o nome no player de pré-escuta.

**Validação:** 41/41 testes do núcleo C++ passaram no ambiente de preparação. A interface Qt 6 não pôde ser compilada/aberta neste ambiente e precisa de validação visual no Windows 11. O pacote mantém os arquivos integrais do projeto, não é patch de substituição.

## Início no Windows 11

1. Extraia **este ZIP inteiro** em **uma pasta nova**. Não copie arquivos para dentro da R19 ou R20.
2. Abra `CATARINA_R21_COMPLETA`.
3. Execute `COMPILAR_E_ABRIR_R21.bat` (MSYS2 e Qt6 já instalados).
4. Após compilar, abra com `ABRIR_R21.bat` (sem recompilar).
5. Se o compilador parar, envie `COMPILACAO_WINDOWS_LOG.txt` da R21.
6. Faça a validação inicial com a saída AR fisicamente isolada do transmissor.

## Biblioteca — R21

- **Arquitetura em painéis:** PLAYLIST à esquerda, BIBLIOTECA com pré-escuta no centro, BOTÕES/LEITURA à direita. Painéis podem ser movidos, redimensionados e travados. Posições são lembradas.
- **Pastas compactas:** cartões de 98 x 86 px, ícones de 49 px, faixas com cabeçalho de 16 px e espaçamento vertical de apenas 1 unidade. A distância **acima e abaixo** das pastas foi reduzida.
- **Banco de ícones:** 24 ilustrações próprias coloridas, arquivos-fonte SVG e miniaturas PNG incorporadas ao programa. Abra `FERRAMENTAS / AJUSTES → ACERVO / ÍCONES → CADASTRAR PASTAS` para escolher um ícone da galeria ou imagem externa. Para uma pasta já cadastrada, use `PERSONALIZAR ÍCONE`. Nenhum arquivo é criado dentro das pastas de áudio.
- **Arrastar pasta para a GRADE:** pasta tem MIME próprio. O sorteio acontece *ao soltar* na GRADE e grava o caminho exato escolhido. Respeita o rodízio e evita repetições quando possível; pastas pequenas continuam podendo ser utilizadas. O áudio individual continua com arrastar específico sem sorteio.
- **Nomes limpos:** arquivos sem extensões/códigos na lista. Dentro de categoria MÚSICAS: quando há nome separado por ` - `, a parte do artista fica em MAIÚSCULAS, título em minúsculas e conteúdo dos parênteses em minúsculas. Apresentação apenas; nomes físicos permanecem intactos.
- **Pesquisa:** na raiz busca arquivos de TODAS as pastas cadastradas, inclusive LEITURA/TXT. Dentro de uma pasta filtra apenas seus arquivos. Busca sem diferenciar acentos e maiúsculas/minúsculas, incremental para não bloquear o estúdio.
- **Pré-escuta:** casinha imediatamente ao lado do campo de pesquisa; Play / Stop / Refrão e barra de posição logo abaixo. STOP limpa o nome do áudio, não somente os contadores. A saída de PRÉ continua protegida contra seleção da saída AR.
- **Menu direito em arquivos:** pré-escutar, editar marcadores e inserir na GRADE. O editor usa o registro do acervo correspondente ao arquivo.
- **Relógio de duração:** desligado por padrão; ligado mede durações em sequência e armazena cache, sem bloquear a operação.
- **Painéis:** `🔒 PAINÉIS` permite movimentar/encaixar ao destravar; `FERRAMENTAS / AJUSTES > PAINÉIS / VISUAL > RESTAURAR POSIÇÕES` volta à ordem aprovada.

## Ferramentas / Ajustes

MIXER, PAINÉIS/VISUAL, ACERVO/ÍCONES, GRADE/MAPA, MIXAGEM, MARCADORES e DIAGNÓSTICO em uma janela. O Mixer reutiliza as saídas/controles de volume originais. Fechar Ajustes não mexe no áudio.

## Funcionalidades preservadas

Motor AR, transições secas, saída independente dos botões, GRADE/MAPA, reprodução contínua, LEITURA/TXT, marcadores e suporte à migração não destrutiva dos dados das versões anteriores. A R21 usa identificação e pasta de dados independentes.

## Testes e limites de validação

Os **41 testes C++ do núcleo** passaram neste ambiente, incluindo GRADE/MAPA, encaixe seco, volume integral, LEITURA e sorteios. Os testes **não substituem** a execução da interface Qt6 no Windows, que precisa da compilação local. Este ambiente não dispõe das bibliotecas Qt6 para compilar a interface gráfica.

A temperatura no topo ainda é informação manual, não previsão online. A barra de progresso existente foi preservada; a forma de onda real permanece para outra etapa. Ícones já podem ser escolhidos nos botões, mas os ícones nas linhas da GRADE ficam para uma etapa posterior, como combinado.

**Não existem patches, hotfixes ou substituições de arquivos nesta entrega.** É o projeto completo em um único ZIP.
