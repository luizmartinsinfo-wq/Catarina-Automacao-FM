# REV6.12.2 — Acervo livre (pacote de código-fonte para teste)

Base: pacote REV6.12.1 fornecido pelo operador. Motor de áudio, streaming, rotas, playlist, TTS e arquivos de programação não foram alterados nesta etapa.

## Uso
1. Faça backup dos dados e configurações atuais. Extraia o ZIP em pasta nova. Execute `GERAR_EXE_WINDOWS.bat` para compilar usando o MSYS2/Qt já instalado. O executável identificado ficará em `dist\CatarinaFM_R21Z18F_REV6_12_2_ACERVO_LIVRE.exe`; há também o EXE padrão e DLLs em dist. Não substitua a instalação em transmissão antes dos testes.
2. Abra Ajustes > Acervo > Pastas e áudios. Selecione VHT (ou a pasta que deveria conter os áudios), clique RECUPERAR VÍNCULOS e confirme. O destino deve ser o local real dos arquivos. O sistema salva uma cópia do catálogo antes da recuperação. Confira o total recuperado e os pendentes. Não é necessário apagar os cadastros anteriores. Arquivos cujo conteúdo mudou, caminhos ambíguos, conflitos de código ou mudança incompatível com o MAPA continuam pendentes; não são recodificados. A transferência preserva ID e código individual. Se o código da pasta anterior ainda estiver em uso na GRADE, o sorteio por aquele código pode mudar; confira antes de ir ao ar.
3. Selecione a pasta > PERSONALIZAR > Grupo de organização na Biblioteca. Escolha o grupo e salve. Em GERENCIAR GRUPOS, crie, renomeie, exclua ou mova o grupo selecionado para cima/baixo. Ao excluir, as pastas vão para SEM GRUPO, não são removidas. Feche o Acervo para atualizar a Biblioteca. Grupos iniciais são sugestões para migração (COMANDOS, GERAL, MÚSICAS, VINHETAS); todos podem ser editados. Comandos nativos, que não são pastas, ficam disponíveis mesmo se COMANDOS for excluído. A categoria técnica de pastas existentes continua protegida, separada do grupo visual; ao recuperar um vínculo, o registro assume a categoria técnica compatível do destino. Não há movimentação física de arquivos.
4. Confira GRADE/MAPA, códigos individuais, marcadores, botoneira, cinco saídas e streaming com a saída AR isolada do transmissor. Confirme grupos após fechar/reabrir o programa. Teste com cópia dos dados antes do uso em produção.

## Validação
- Cinco testes C++ compilados e executados no Linux: StreamingRev612, CadastroManualPastasV08, RodizioComercialV091, CategoriaGeralRev691 e AcervoLivreRev6122 (todos aprovados).
- O teste novo cobre vínculo órfão, transferência explícita, preservação de ID/código, conteúdo alterado, persistência, resolução GRADE, repetição, origem ainda ativa e proteção C000-C999.
- Não houve compilação da interface Qt nem geração de EXE neste ambiente (Qt 6.8/MSYS2 Windows não disponíveis). O script Windows inclui a validação do novo teste antes de publicar o EXE.
- Otimizações pontuais: índice de caminhos no escaneamento, contagens por código/pasta e redução de atualizações repetidas da tabela. A varredura de disco ainda é síncrona; revisão completa de desempenho/threads e teste prolongado ficam para etapa seguinte.
