# CATARINA AUTOMACAO FM — R21Z18E | HORA CERTA + PONTUALIDADE

Base: codigo-fonte completo da R21Z18D. Esta atualizacao nao gera nem inclui EXE.

## Correcoes

1. Biblioteca: a HORA CERTA que ja aparece pronta e um **comando**, nao uma segunda pasta de voz. Agora fica no grupo **COMANDOS** junto com PAUSA. Bancos cadastrados aparecem somente no grupo **HORA CERTA** com seus nomes; um banco chamado genericamente HORA CERTA passa a mostrar VOZ: <codigo>.
2. Drag & drop: a tabela da GRADE/MAPA antes aceitava o MIME do comando PAUSA mas rejeitava HORA_CERTA. Agora ambos sao aceitos. Ao soltar, a insercao continua pela Timeline e pelas protecoes existentes: itens anteriores/NO AR nao sao modificados, e a persistencia eh atomica.
3. A HORA CERTA automatica funciona com **uma unica voz cadastrada**. O teste R21Z valida esta regra. Nao e obrigatorio ter duas pastas de voz. O comando usa FR (opcional), HORA_XX e MIN_YY (exceto MIN_00 opcional). **Audio pre-gravado de uma voz continua indispensavel**: o comando nao contem gravacoes e nao usa TTS improvisado. Se nao existir sequer uma pasta/voz com os trechos necessarios, a execucao informa pendencia e preserva o fluxo seguro, sem inventar hora.
4. Cartao PONTUALIDADE: largura **132 px**, altura **90 px**, titulo / previsao / programa distribuidos em tres linhas. Tooltip com horario cadastrado, previsao, status e diferenca. Em tela estreita, apenas o icone compacto, ainda clicavel.

## Testes

- Testes do nucleo C++: **73/73 aprovados**, incluindo novo caso de uma unica voz cadastrada selecionada pelo comando HORA_CERTA.
- Validacao estatica do caminho de MIME: biblioteca gera HORA_CERTA, PlaylistTable aceita HORA_CERTA, MainWindow insere o comando na Timeline.
- Interface Qt6/Windows **NAO compilada aqui** (Qt6 nao esta instalado no Linux). Necessario testar arrasto de comando, arrasto de banco e dimensoes do cartao no Windows, com o AR fisicamente isolado do transmissor.

## Teste no Windows, com AR isolado

1. Abra COMANDOS na Biblioteca, arraste HORA CERTA para um item futuro na GRADE.
2. Confirme que aparece **HORA CERTA (SORTEIO DE VOZ)** e que continua apos reabrir o aplicativo.
3. Cadastre uma unica pasta/voz em Ajustes > Acervo > Organizacao: HORA CERTA; teste comando no horario correspondente aos arquivos HORA_XX/MIN_YY presentes.
4. Arraste a pasta de voz do grupo HORA CERTA e confirme que a GRADE mostra **HORA CERTA - <codigo>**.
5. Confira o topo: PONTUALIDADE deve ter aproximadamente a largura dos indicadores de EM EXECUCAO/PROXIMO e texto centralizado.

Nao copiar para a versao em operacao sem testar e validar.
