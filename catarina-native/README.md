# Catarina Automação FM — Nativo (protótipo 01)

Primeira base **separada** do Catarina Automação FM R4P47, para Windows 11.
O objetivo é migrar com segurança, mantendo a aparência e os dados existentes.

## Atualização do Estúdio — programação consolidada de 24 horas

- A aba principal do Estúdio mostra **24 faixas horárias completas**, da hora atual até a próxima virada de 24 horas, inclusive as horas sem blocos.
- Cada faixa reúne as quantidades de blocos **GRADE** e **MAPA**, referências de áudio, pendências e a situação geral. Clique na faixa para expandir os itens e dê dois cliques para ir à linha do tempo.
- As abas **ÁUDIOS · LINHA DO TEMPO** e **BLOCOS · GRADE/MAPA** mostram todos os itens e seus respectivos códigos, programas e diagnósticos do cadastro.
- A visão usa os TXT e o `cadastro.json` em modo de leitura, sinalizando GRADE, MAPA ou cadastro ausentes. Há atualização periódica e um botão de atualização manual, preservando a seleção e a posição de rolagem.
- **FILA DE EXECUÇÃO · AR** permanece em aba independente, com as funções originais. Nenhum bloco da visão de 24 horas é enviado automaticamente ao AR por essa interface.
- Para testar a integração, selecione um bloco na aba ÁUDIOS ou BLOCOS e clique em **Preparar bloco (teste)**. A ação solicita confirmação, exige AR completamente parado e não altera os TXT originais.
- O executável dessa atualização é gerado pelo fluxo `build-catarina-native.yml`, no pacote `Catarina_Nativo_Estudio_24H_02_Windows_x64`.

## Novas funções — pacote 03

- **Localizar:** pesquisa por horário, código, nome de áudio, origem GRADE/MAPA e nome do programa. Filtra as abas ÁUDIOS e BLOCOS sem esconder as 24 faixas da visão horária.
- **NA FILA / PREPARADOS:** cada faixa mostra a quantidade de blocos já presentes na fila de execução e os registrados como preparados. Não implica que tenham sido transmitidos.
- **Próximos 2 blocos (teste):** ação manual, com confirmação, que lê novamente GRADE/MAPA e verifica arquivos e cadastro. Considera a janela de até 4 horas, admite no máximo 2 blocos inteiros e 12 áudios totais e não repete os já preparados. É bloqueada se o AR estiver tocando/pausado ou se o alimentador/relógio rígido estiver ativo. Blocos com horário rígido, ausentes ou com comandos ainda não prontos ficam de fora; TTS novo não é gerado em lote.
- **Copiar pendências:** copia um relatório de consulta com horário, origem, código e motivo do problema. Útil para conferir cadastro e enviar diagnósticos sem editar os arquivos.
- A preparação manual de um único bloco também verifica duplicações e códigos estáticos antes de solicitar a geração de TTS.
- Fluxo de Windows x64: `Catarina_Nativo_Estudio_24H_03_Windows_x64`.

## Novas funções — pacote 04

- **Pré-escuta da programação de 24 horas:** nas linhas de áudio, um duplo clique ou o botão de pré-escuta reproduz apenas pelo canal CUE, sem disparar PLAY no AR. O caminho real MP3/WAV vem da resolução do cadastro; códigos dinâmicos, arquivos ausentes e hora certa ainda sem arquivo não são apresentados como áudio reproduzível.
- **Ir para agora:** seleciona e abre a faixa horária corrente na visão central, sem alterar o item tocando.
- **Próxima pendência / Só pendências:** facilita percorrer e filtrar problemas de GRADE/MAPA. A pesquisa continua disponível e as 24 faixas horárias permanecem completas.
- **Conferir sequência:** simula a próxima preparação de até 2 blocos, mostrando quantidades e impedimentos sem inserir nada na fila e sem precisar parar o AR. A ação de inserir continua com confirmação e proteções próprias.
- A aba ÁUDIOS indica o nome do arquivo MP3/WAV efetivamente escolhido; a seleção por pasta continua estável por bloco.
- Pacote de Windows x64: `Catarina_Nativo_Estudio_24H_04_Windows_x64`.

## Novas funções — pacote 05

- A aba **PROGRAMAÇÃO COMPLETA · ÁUDIO A ÁUDIO** agora abre primeiro no Estúdio 24H. Exibe todos os códigos de GRADE/MAPA em ordem temporal; a visão **RESUMO · 24 HORAS** continua disponível, mas sem pintar uma hora inteira de vermelho quando falta um único arquivo.
- A tabela detalhada separa **CADASTRO** (resolução do TXT) de **EXECUÇÃO / AR**. A situação real vem do motor: **TOCANDO AGORA**, **NA FILA**, **DESATIVADO** e **JÁ TOCADO** (item que entrou no AR nesta sessão). Pendências permanecem **ARQUIVO AUSENTE** e não recebem falsamente o estado "na fila".
- Os indicadores se atualizam ao iniciar/trocar áudio e quando a fila muda, sem recriar as linhas, reposicionar a rolagem ou operar os decks de áudio. A correspondência exige a chave exata do bloco e, quando fornecidos, o código e o caminho do arquivo, respeitando códigos repetidos no mesmo bloco.
- **Ir para agora** vai diretamente à programação áudio a áudio perto do horário atual. **Localizar no AR** encontra o item realmente tocando, se ele veio de um bloco TXT (não confunde áudio manual com programação). A lista preserva a ordem da programação, sem permitir ordenação acidental pelas colunas.
- A execução, o alimentador TXT, os arquivos originais e a transição seca das vinhetas não foram modificados nesta atualização.
- Pacote de Windows x64: `Catarina_Nativo_Estudio_24H_05_Windows_x64`.

## Novas funções — pacote 06

- O alimentador automático de **blocos sem horário rígido** pode preservar os áudios válidos de um bloco parcialmente ausente. Ele ignora somente posições cujo diagnóstico indica código sem arquivo, MP3/WAV indisponível ou grupo comercial sem versões ativas, sem reordenar os demais itens.
- Um bloco sem nenhum áudio recuperável **não** é enviado para a fila. TTS não preparado, hora certa sem banco, comandos dinâmicos não resolvidos, mistura de música/comercial e versões ambíguas **continuam bloqueando o bloco inteiro**, evitando transmissão incorreta.
- O botão manual **Preparar bloco (teste)** oferece a mesma recuperação controlada, exibindo na confirmação quais códigos/arquivos foram ignorados. O operador pode cancelar; não altera TXT, cadastro ou MP3.
- O Estúdio registra `TXT_AUDIO_AUSENTE_IGNORADO` no log de eventos e mostra quantos arquivos foram ignorados na última passagem do alimentador.
- Os **horários rígidos e a preparação em lote** continuam com validação integral; não aplicamos a recuperação parcial a cortes automáticos nem a lotes sem aviso explícito.
- Testes simulados cobrem preservação de VHT de entrada e saída, ordem dos comerciais, bloco inteiramente ausente e bloqueio de comandos inseguros.
- Pacote de Windows x64: `Catarina_Nativo_Estudio_24H_06_Windows_x64`.

## Novas funções — pacote 07

- A programação central agora oferece **Editar bloco no rascunho** a partir da seleção em RESUMO, ÁUDIO A ÁUDIO ou BLOCOS. Uma nova aba mostra individualmente os códigos do bloco escolhido.
- No rascunho é possível **arrastar e soltar**, **subir**, **descer** e **excluir** códigos, inclusive comerciais. **Desfazer** (Ctrl+Z) recupera a última alteração e **Descartar este bloco** restaura o original mediante confirmação.
- As mudanças de vários blocos permanecem separadas na memória enquanto o aplicativo estiver aberto. É possível alternar entre blocos e copiar a linha TXT revisada para análise; **nenhum TXT é gravado automaticamente** e **a fila/AR nunca é modificada pela edição**.
- Caso o TXT original seja modificado por outro programa durante a edição, o rascunho detecta o conflito e bloqueia a cópia até que o bloco seja descartado e reaberto.
- Se o usuário tentar fechar o Estúdio com modificações somente em memória, aparece uma confirmação para evitar perdas acidentais. Ainda não há publicação direta do rascunho na programação nem persistência após encerrar.
- Testes de simulação verificam reordenação, exclusão, desfazer, alternância entre GRADE/MAPA, conservação de horário rígido e detecção de TXT alterado.
- Pacote de Windows x64: `Catarina_Nativo_Estudio_24H_07_Windows_x64`.

## Novas funções — pacote 08

- **Rascunhos persistentes:** cada movimento, exclusão, desfazer ou descarte salva automaticamente os blocos alterados em `%LOCALAPPDATA%\CatarinaNative\rascunhos_24h.json`, separado dos TXT oficiais e da instalação R4P47.
- Na abertura seguinte, os rascunhos são recuperados por chave estável de bloco (origem, data/hora e nome do TXT). Edições de outros blocos permanecem preservadas mesmo que o operador esteja vendo apenas a janela das próximas 24 horas.
- Se um TXT mudou externamente desde a criação do rascunho, a interface avisa e impede copiar alterações baseadas em conteúdo antigo; o operador pode descartar somente aquele bloco.
- O salvamento é atômico, com arquivo temporário, substituição segura e backup `.bak`. Um arquivo de rascunho corrompido tenta recuperar a versão anterior sem escrever nos TXT da GRADE/MAPA.
- Há botão **Salvar rascunhos** e salvamento ao fechar. Se o salvamento falhar e houver alterações, o fechamento solicita confirmação antes de perder dados da sessão.
- Testes simulados verificam o retorno do rascunho após reinício, conflitos e restauração por backup.
- Pacote Windows x64: `Catarina_Nativo_Estudio_24H_08_Windows_x64`.

## Novas funções — pacote 09

- O editor de rascunho aceita **inserir um ou até 40 códigos de uma vez** após o item selecionado. Se nada estiver selecionado, acrescenta ao final do bloco.
- **Duplicar código** cria uma segunda ocorrência logo após o item selecionado, preservando a primeira. Ambos os comandos entram no histórico de desfazer e no salvamento automático.
- A inserção rejeita comentários, caracteres de controle e listas exageradas antes de alterar os dados. Um único Ctrl+Z desfaz o lote inteiro.
- TXT e áudio no AR continuam intocados: inserção e duplicação atuam apenas na revisão separada.
- Pacote Windows x64: `Catarina_Nativo_Estudio_24H_09_Windows_x64`.

## Atualização do Estúdio 24H — revisão consolidada (pacote 10)

- A programação detalhada identifica na coluna **EDIÇÃO** quando um bloco tem modificações em rascunho, sem mudar seu estado real de execução no AR.
- **Só editados** filtra as abas de ÁUDIOS e BLOCOS pelos rascunhos existentes, inclusive recuperados de sessões anteriores. Não altera o resumo das 24 horas nem a fila no AR.
- **Relatório de alterações:** compara TXT original e códigos editados de todos os blocos com modificações, sinalizando alterações externas do TXT e blocos fora da janela de 24 horas. Pode ser copiado para a área de transferência.
- **Exportar relatório TXT:** salva um documento explicitamente marcado como NÃO EXECUTAR, em pasta escolhida pelo usuário. A exportação é bloqueada se o caminho estiver dentro das pastas oficiais GRADE ou MAPA, inclusive subpastas. Não existe publicação direta do rascunho no AR.
- Testes cobrem comparação, conflito de origem, proteção das pastas de programação e preservação do TXT.
- Pacote Windows x64: `Catarina_Nativo_Estudio_24H_10_Windows_x64`.

## Atualização do Estúdio 24H — ocorrências por código (pacote 11)

- Selecionar um áudio na programação de 24 horas destaca, em amarelo, as demais linhas que usam o **mesmo código** (GRADE ou MAPA). A comparação ignora diferenças entre letras maiúsculas e minúsculas e nunca destaca a linha fictícia `—`.
- O rodapé da barra de operações exibe quantas ocorrências existem e os primeiros horários; ao passar o mouse sobre o resumo é possível consultar a relação completa, incluindo origem, posição e situação de cada áudio.
- **Ocorrência anterior/próxima:** navega entre todas as repetições, inclusive quando houver filtros ativos, retornando ao começo/fim da lista conforme necessário.
- **Copiar ocorrências:** fornece um relatório de texto com os horários e as posições para conferir inserções e veiculações; não escreve nos TXT nem muda a fila em transmissão.
- Botões operacionais da programação passam a quebrar linha conforme a largura da janela, evitando esconder os comandos novos em monitores menores.
- Simulação automatizada verifica código repetido, ordem temporal, navegação circular e texto exportado.
- Pacote Windows x64: `Catarina_Nativo_Estudio_24H_11_Windows_x64`.

## Atualização do Estúdio 24H — edição rápida na programação (pacote 12)

- A lista **PROGRAMAÇÃO COMPLETA · ÁUDIO A ÁUDIO** agora oferece **Editar aqui**. O botão expande um painel compacto abaixo da própria programação; não exige alternar para a aba de edição completa.
- Ao selecionar um áudio, o painel identifica o bloco GRADE/MAPA correspondente e destaca a posição mais próxima do código no rascunho, inclusive quando o código aparece repetido ou a ordem já foi modificada.
- Dentro desse painel, é possível **subir**, **descer**, **duplicar**, **excluir**, **inserir vários códigos**, **desfazer** e **copiar o bloco revisado**. Um botão abre o mesmo bloco no editor completo, onde permanece disponível o arrastar/soltar.
- O painel indica explicitamente que mostra o **rascunho**, não a fila do AR. As alterações usam o mesmo salvamento separado e a mesma proteção contra TXT original alterado externamente. A coluna EDIÇÃO na programação recebe a marca de rascunho.
- Nenhuma edição rápida altera a reprodução, MAPA, GRADE, cadastro, MP3 ou lista oficial; somente o operador pode copiar o texto revisado para conferência.
- Testes cobrem seleção quando há códigos duplicados, removidos e blocos vazios, além das operações de edição já verificadas no pacote anterior.
- Pacote Windows x64: `Catarina_Nativo_Estudio_24H_12_Windows_x64`.

## Atualização do Estúdio 24H — arrastar e comparar rascunhos (pacote 13)

- O painel **Editar aqui** permite agora **arrastar e soltar** códigos na sequência revisada, inclusive comerciais com o mesmo nome/código, usando a posição exata como referência.
- Arrastar só é permitido dentro do **mesmo bloco GRADE ou MAPA** aberto no rascunho. Não é possível levar itens para outro bloco nem mover o áudio no AR; o drop valida origem, destino e quantidade antes da alteração.
- Com o foco na tabela de rascunho rápido, **Delete** remove o código selecionado e **Ctrl+Z** desfaz a última edição daquele bloco, sem afetar os atalhos da fila de execução.
- O painel exibe **TXT ORIGINAL** e **RASCUNHO** lado a lado, com texto completo ao passar o mouse, e indica se há modificações ou se o TXT externo mudou.
- Cada mudança continua passando pelo histórico de desfazer e pelo salvamento automático com cópia de segurança, isolados do acervo e do alimentador TXT.
- Testes verificam o bloqueio de arraste cruzado entre GRADE/MAPA, posições inválidas e ações sem deslocamento.
- Pacote Windows x64: `Catarina_Nativo_Estudio_24H_13_Windows_x64`.

## Atualização essencial — alimentação contínua (pacote 14)

- O alimentador automático de GRADE e MAPA verifica **o tamanho do bloco inteiro** antes de iniciar a preparação e de chamar a API TTS. Se não houver vagas suficientes na fila de 12 itens, espera a próxima passagem, sem gerar voz à toa.
- Quando um bloco aguarda espaço, **não ultrapassa esse bloco para incluir outro menor**: preserva a sequência da programação, inclusive a ordem de músicas e comerciais.
- Blocos vazios ou maiores que o limite total da fila recebem aviso e não consomem TTS. Blocos com horário rígido continuam sob responsabilidade do agendador específico.
- Após uma geração assíncrona, confere novamente a fila real e a existência do bloco antes de incluí-lo. Se o operador tiver acrescentado itens ou desligado o alimentador, o bloco não é inserido fora de capacidade nem duplicado.
- A prévia visual extra foi adiada. A programação de 24 horas, a edição em rascunho e as transições existentes permanecem sem alteração neste pacote. A aprovação da compilação não equivale a teste no AR da emissora.
- Pacote de Windows x64: `Catarina_Nativo_Estudio_24H_14_Windows_x64`.

## Proteção do relógio rígido — pacote 15

- O agendador de horários rígidos impede **duas tentativas simultâneas** para o mesmo bloco quando o relógio de 1 segundo dispara durante uma preparação assíncrona.
- A tolerância de 8 segundos é conferida antes e depois da preparação TTS e novamente imediatamente antes de acionar o motor. Comerciais prontos tarde demais não entram no AR fora da hora prevista.
- Se o operador desligar o agendador durante a preparação, o bloco não será disparado ao concluir.
- Um bloco ainda em preparação não é falsamente marcado como horário perdido por outra passagem do relógio. Falhas de prazo são registradas e exibidas.
- O comportamento foi coberto por testes de limite de horário. A validação com relógio real e a mesa de som continua necessária antes de uso ao vivo.
- Pacote Windows x64: `Catarina_Nativo_Estudio_24H_15_Windows_x64`.

## Integridade da fila no motor de áudio — pacote 16

- A capacidade máxima de **12 itens automáticos** agora é verificada **dentro do bloqueio do próprio motor**, no instante exato de incluir um bloco GRADE/MAPA. Isso fecha a possibilidade de a fila mudar entre a conferência da interface e a inserção.
- A inclusão exige um **bloco inteiro**, com todas as entradas identificadas pela mesma chave de origem, data, horário e TXT; blocos com chaves inconsistentes ou com mais de 12 áudios são recusados.
- A comparação das chaves de blocos é independente de maiúsculas/minúsculas, inclusive para o bloco que está tocando, impedindo duplicação de comerciais e músicas por variação de nomes.
- Se a fila mudar enquanto o motor processa a inclusão, o alimentador espera espaço para o bloco atual, **sem passar um bloco posterior à frente**.
- O disparo de horário rígido também exige um bloco consistente; continua preservando entradas manuais já presentes na fila. Testes cobrem capacidade exata, fila cheia, duplicação e validação dos códigos.
- A alteração não mexe na transição seca das vinhetas nem nos dispositivos AR, botões e pré-escuta. O executável foi compilado em CI; testar antes de colocar no AR ao vivo.
- Pacote Windows x64: `Catarina_Nativo_Estudio_24H_16_Windows_x64`.

## Leitura real de GRADE/MAPA e virada do dia — pacote 17

- A programação musical agora aceita também **GRADE.txt** como arquivo geral, com seções `[DOMINGO]`, `[SEGUNDA]` etc., além dos nomes individuais `DOMINGO.txt` e datas `dd-MM-aaaa.txt`. **SEMANA.txt** pode servir de base para dias úteis, inclusive para a GRADE.
- A prioridade continua segura: primeiro arquivo de **data específica**, depois **dia da semana**, depois `SEMANA.txt` (dia útil), finalmente `GRADE.txt`/`MAPA.txt` como fallback.
- A visão de 24 horas alerta **PASTA CONECTADA SEM PROGRAMAÇÃO DO DIA**, distinguindo uma pasta existente de um TXT efetivamente encontrado com blocos para a janela. Mostra o número de blocos lidos de cada fonte.
- Testes automatizados usam GRADE.txt e MAPA.txt reais em pastas temporárias: sábado 23:55, comercial sábado 23:57, comercial rígido e música domingo 00:00, e os blocos seguintes. Verificam ordem no mesmo minuto, 24 faixas horárias, prioridade da data especial e horários sem programação.
- Não foi criada reprodução fictícia para os códigos ausentes: a resolução ainda exige um MP3/WAV cadastrado e existente. Nem o TXT original nem o AR são alterados pela leitura.
- Pacote Windows x64: `Catarina_Nativo_Estudio_24H_17_Windows_x64`.

## Códigos comerciais com variantes no MAPA — pacote 18

- Arquivos como `C053-A_APOIO.mp3` ou `C088-B_SPOT.wav` agora são reconhecidos pelo **código específico** (`C053-A`, `C088-B`) quando a programação do MAPA aponta a variante.
- A variante também continua disponível pelo **código-base** (`C053`, `C088`) para manter o rodízio já previsto e preservar compatibilidade com comerciais antigos.
- A leitura continua limitada a diretórios de comerciais explicitamente configurados ou descobertos a partir da pasta do MAPA: não busca em unidades inteiras nem inventa MP3 para códigos sem arquivo.
- Testes automatizados conferem `C053-A`, `C053-B`, a escolha exata de cada arquivo e a possibilidade de usar o código-base.
- Os demais códigos pendentes do diagnóstico, como `APOIOCULT`, `SINALDAHORA` e `HORACC`, ainda exigem cadastro ou caminhos de áudio válidos; não são tratados como reprodução pronta sem arquivo real.
- Pacote Windows x64: `Catarina_Nativo_Estudio_24H_18_Windows_x64`.

## Busca segura do acervo comercial em pastas separadas — pacote 19

- O cadastro agora também usa a **biblioteca selecionada no Estúdio** como ponto de partida para localizar as subpastas `COMERCIAIS`, `SPOTS`, `JINGLES` e os caminhos legados `Audios/Comerciais`.
- Se a pasta de músicas foi selecionada e os comerciais estão na **pasta irmã**, o motor passa a encontrá-los mesmo quando **GRADE/MAPA estão em outra unidade ou compartilhamento de rede**.
- Se o operador selecionar diretamente uma pasta comercial, ela também é reconhecida. A busca fica restrita a pastas de comerciais identificáveis ou explicitamente configuradas; não percorre a unidade inteira nem confunde arquivos musicais com comerciais.
- As múltiplas versões de um comercial são ordenadas por caminho antes do rodízio, evitando variações da escolha quando o cache do cadastro é atualizado.
- Testes simulam pasta MAPA separada do acervo, biblioteca musical com pasta `COMERCIAIS` irmã, escolha direta da pasta de comerciais e estabilidade do rodízio após recarga.
- Códigos sem MP3/WAV real permanecem pendentes, com segurança. O pacote não modifica os arquivos existentes no acervo.
- Pacote Windows x64: `Catarina_Nativo_Estudio_24H_19_Windows_x64`.

## Códigos associados manualmente e caminhos comerciais válidos — pacote 20

- Os códigos especiais do MAPA (`APOIOCULT`, `APOIOSAIDA`, `SINALDAHORA`, `HORACC`, `SPOTS`) **continuam pendentes** quando não têm associação explícita com arquivo no cadastro. Conforme orientação do operador, não há atribuição automática por nome, pasta parecida ou comando presumido.
- Códigos associados manualmente a arquivos MP3/WAV reais no `cadastro.json` são respeitados, inclusive vinhetas dentro do MAPA. As referências sem associação continuam visíveis no diagnóstico e não disparam áudios inventados.
- Para um código comercial `C000`–`C999` (incluindo variantes como `C053-A`), quando o cadastro contém um caminho antigo sem arquivo e o sistema encontra um MP3/WAV comercial **existente** nos diretórios autorizados, a preparação ignora apenas o caminho quebrado e preserva a versão real.
- Mais de uma versão comercial válida mantém rodízio determinístico; códigos arbitrários ambíguos continuam exigindo escolha manual. A validade de grupos comerciais cadastrados continua sendo aplicada, sem contornar grupos expirados ou desativados.
- Testes simulam um código auxiliar vinculado manualmente, quatro códigos ainda pendentes e um comercial `C053` com referência antiga quebrada, mas arquivos comerciais atuais disponíveis. A validação com o acervo e o áudio do Windows 11 continua necessária antes de colocar no AR.
- Pacote Windows x64: `Catarina_Nativo_Estudio_24H_20_Windows_x64`.

## Estabilização do núcleo GRADE/MAPA — alterações preparadas para teste

### Grade contínua — revisão visual e retomada para testes

- A primeira tela do painel passou a ser **GRADE CONTÍNUA · 24H**: é uma única sequência visível de músicas, vinhetas e comerciais. O áudio em reprodução é a linha **NO AR**, e os demais seguem na própria lista. A preparação técnica em lotes de até 12 arquivos é apenas um buffer interno e não deve se apresentar ao operador como outra grade.
- As linhas mostram **NO AR**, **NA FILA**, **DESATIVADO**, **PROGRAMADO** ou pendências, sem duplicar arquivos já associados aos TXT. A seleção, a rolagem e a pesquisa da lista são preservadas durante atualizações. O estado PROGRAMADO indica que o TXT prevê aquele item, mas ele ainda não foi preparado no buffer de execução.
- A grade permite pré-escutar no canal CUE e subir, descer, ativar/desativar ou excluir entradas que já tenham entrado no buffer. Códigos futuros podem ser abertos no editor de rascunho sem alterar o AR. Os diagnósticos e ajustes avançados permanecem como ferramentas secundárias, não como outra programação.
- Ao pressionar **PLAY** com a alimentação TXT habilitada, a programação fica armada para se manter em execução, inclusive quando o próximo bloco só chegar após uma leitura assíncrona. Não é necessário marcar uma segunda opção de continuidade. **STOP** desarma também os disparos comerciais rígidos; reiniciar o aplicativo não inicia transmissão sem novo PLAY.
- A leitura contempla os dias adjacentes, permitindo seguir pela meia-noite. O motor prepara os próximos arquivos antes do esvaziamento do buffer; **continuidade sem silêncio ainda precisa ser comprovada em teste real de Windows 11**. Arquivos ausentes, comandos bloqueados ou falha de saída podem interromper o AR e continuam exigindo diagnóstico.
- A grade visual não é um segundo alimentador e não dispara PLAY. Testes simulados cobrem item no AR, buffer, pendências TXT e áudio manual.
- Layout em preparação: precisa de conferência visual e operacional no Windows 11 antes da geração de nova versão para uso real.

- O leitor de TXT agora separa os erros por fonte **e por dia**. Um erro no MAPA não apaga a GRADE, e uma seção inválida do domingo não descarta os blocos válidos do sábado antes da meia-noite.
- A fila automática, a visualização de 24 horas, a prévia, o lote manual e o agendador de horários rígidos usam a mesma leitura independente, com mensagens de erro que identificam qual TXT falhou. Nenhuma rotina modifica os TXT originais.
- Horários rígidos também aplicam a política já testada de ignorar **somente arquivos comprovadamente ausentes**, preservando a sequência dos demais MP3/WAV reais; TTS indisponível, hora certa inválida e conflitos continuam sendo bloqueios, sem inventar áudio.
- Antes de reservar as 12 posições máximas da fila automática, o alimentador agora conta os **MP3/WAV realmente disponíveis** e os comandos TTS previstos. Códigos do TXT ainda sem arquivo manualmente associado não ocupam vagas fictícias nem fazem um bloco válido parecer grande demais.
- O motor distingue falha ao **abrir a saída WASAPI** de falha ao ler um MP3: quando a placa de áudio não inicia, o item é devolvido ao começo da fila e os próximos comerciais e músicas são preservados. Se a saída auxiliar de crossfade falhar, a faixa atual segue até o fim, sem tentar o mesmo erro a cada 50 ms.
- O término de cada faixa agora carrega um **identificador de geração da reprodução**. Se o operador pressionar Próximo, ocorrer uma transição ou um corte comercial e o callback de término do áudio anterior chegar atrasado, o motor descarta esse evento antigo — mesmo que o mesmo deck WASAPI já esteja tocando outra música. Essa proteção evita que uma faixa nova seja pulada duas vezes por concorrência.
- A validação da geração é feita **duas vezes**: ao receber o término e novamente sob o bloqueio que escolhe a próxima faixa. Isso cobre o intervalo em que o operador pode pressionar Próximo, PAUSA ou o horário rígido pode cortar o AR. Se PAUSA ocorrer nesse intervalo, PLAY continuará pela próxima faixa sem tentar retomar um áudio que já terminou. O avanço por silêncio final também utiliza a mesma proteção.
- Se o dispositivo WASAPI falhar **durante** uma música, o áudio interrompido volta ao início da fila, os seguintes são preservados e a retomada automática fica bloqueada até o operador conferir a saída e pressionar PLAY. Erros de leitura/decodificação de MP3 não são classificados como falha de placa e não criam repetição infinita.
- Se a falha atingir um **comercial de horário rígido**, o bloco interrompido é retirado da fila (os blocos futuros continuam lá): não será executado atrasado ao religar a placa. O agendador só confirma um disparo rígido quando algum áudio do próprio bloco efetivamente inicia; se todos falharem, preserva a programação futura sem antecipá-la.
- Testes determinísticos cobrem classificação da falha de saída, recuperação de música, descarte de comercial rígido expirável e proteção contra callbacks de gerações antigas. Os testes não substituem validação WASAPI real no Windows 11.
- A política de aceitação dos callbacks recebeu testes determinísticos para áudio atual, geração obsoleta, deck antigo e reprodução interrompida. As regras de vinheta seca (volume integral, transição curta) não foram modificadas.
- Essa proteção usa uma política de recuperação de fila verificável por testes sem placa de som. Ainda faltam compilar e confirmar o comportamento físico com saída AR, pré-escuta e botões no Windows 11.
- A atualização de status da fila do AR na linha do tempo de 24 horas não força mais o recarregamento integral das listas de áudios e blocos quando a programação TXT não mudou. A coluna de horas pode refletir os estados novos preservando a seleção e a rolagem do operador, reduzindo saltos visuais durante edição.
- O agendador dos comerciais em horário exato agora consulta a GRADE e o MAPA **sem aguardar a leitura no ciclo do relógio de 1 segundo**. Cada ciclo mantém um snapshot próprio; a chegada de novos TXT durante a preparação de TTS não altera os blocos já percorridos. A pré-geração de TTS também não bloqueia a checagem dos horários rígidos. Ao trocar de pasta durante uma leitura, o resultado antigo é descartado.
- Na alimentação automática, a fila de execução é consultada **novamente a cada bloco**, inclusive após a espera por TTS. Se o operador trocar as pastas de GRADE/MAPA, o cadastro ou o banco de hora certa durante a leitura/geração, o alimentador descarta os resultados antigos e espera a próxima leitura, sem misturar programações de fontes distintas. O motor continua conferindo a capacidade e a duplicidade sob bloqueio interno.
- Conflitos entre dois blocos comerciais de horário exato e horários perdidos passam a ser registrados também no log de eventos; não há disparo atrasado para compensar.
- A leitura das fontes diferencia **pasta opcional não configurada** de **pasta configurada que ficou indisponível** (inclusive em rede). Se o MAPA desconectar, o erro é informado explicitamente e a GRADE ainda é lida; o inverso também vale. Ao abrir o aplicativo, uma pasta salva e desconectada **não é substituída silenciosamente** por outra descoberta no computador; o operador precisa confirmar um novo caminho. Assim, o desaparecimento de comerciais não passa despercebido como se a programação estivesse vazia.
- Além da leitura periódica de 12 segundos, a reprodução solicita nova leitura de GRADE/MAPA quando restam **3 áudios ou menos** aguardando na fila. O mesmo pré-carregamento ocorre na abertura do programa se o alimentador já estiver habilitado. A trava contra leituras simultâneas e os limites de capacidade continuam ativos; o carregamento **não aciona PLAY sozinho**. Isso reduz o tempo de espera depois de faixas curtas e alterações manuais, mas ainda não garante reprodução sem intervalos até o teste real com o acervo da emissora.
- Novos testes simulam falha isolada de uma fonte, erro em um dia após meia-noite, bloco rígido parcialmente recuperado, bloco sem áudio real e hora certa ausente.
- **Atenção:** estas alterações são código em preparação para a próxima compilação Windows. Não são garantia de uso no AR; a validação em Windows 11 com o acervo real ainda é necessária.

## O que esta base já implementa no código

- Janela WPF com a paleta e a divisão visual do Estúdio atual.
- Biblioteca local de MP3/WAV (pasta selecionada pelo operador).
- Inserção na grade por dois cliques ou arrastar e soltar; mover e excluir.
- Atualização incremental das linhas da fila: arrastar, ativar/desativar e passar de música não recria toda a grade visual, preservando seleção e posição de rolagem.
- Ativar/desativar um áudio na fila sem mudar sua posição. O item desativado é ignorado apenas quando chega sua vez e essa escolha é preservada no estado salvo.
- A fila mostra estimativa de horário e duração por arquivo, calculada em segundo plano com durações MP3/WAV reais e cache local. Áudio ausente e loop não recebem previsão falsa para os seguintes.
- STOP durante reprodução exige confirmação para reduzir interrupções acidentais na saída AR.
- Reprodução sequencial por WASAPI, Play, Pausa, Próximo e Stop.
- Loop individual para itens da grade, com indicação visual e avanço manual por Próximo.
- Crossfade experimental de 0 a 6 segundos com dois decks WASAPI e volumes independentes por deck.
- Vinhetas identificadas pelo tipo ou pasta têm transição seca de 0,4 s, sem alterar o ganho da própria vinheta. O crossfade regular permanece para músicas.
- Análise de silêncio opcional e em segundo plano (inícios/finais de MP3/WAV), sem alterar originais.
- Prévia da GRADE TXT das próximas 24 horas, somente leitura, respeitando arquivo por data ou dia da semana.
- Leitor compatível com nomes semanais acentuados (`TERÇA-FEIRA.txt`), com `SEMANA.txt` no MAPA de segunda a sexta e com prioridade para `dd-MM-yyyy.txt`. Aceita UTF-8 e TXT antigos salvos em ANSI/Latin-1, sempre com limite de 1 MB e rejeição de horários repetidos.
- Ao iniciar, tenta localizar GRADE/MAPA ao lado do executável ou da pasta de músicas já configurada, sem pesquisar discos inteiros nem alterar escolhas válidas do operador.
- Consulta combinada GRADE/MAPA 24 horas e resolução de códigos pelo cadastro.json original, sem reproduzir automaticamente.
- Editor de rascunho dos códigos de cada bloco, com exportação TXT independente por data e GRADE/MAPA, sem alterar a programação no AR.
- Resolução de `Cxxx` no MAPA: lê os grupos comerciais do cadastro com validade por campanha e versão, seleciona MP3/WAV de forma estável por horário e localiza arquivos `C000_...mp3` nas pastas COMERCIAIS, SPOTS e JINGLES associadas ao MAPA ou à raiz de mídia cadastrada. Leitura estritamente passiva.
- Atalhos `VHT`/`VINHETA` e `MUSIC`/`MUSICA` deixam de ser códigos pendentes: o leitor escolhe arquivos MP3/WAV reais e compatíveis no cadastro e nas pastas de vinhetas/músicas da rádio. Além das pastas padrão, usa também atalhos de pasta do operador registrados em `roots[]` e o layout antigo `Audios/Musicas`, `Audios/Vinhetas`, `Audios/Comerciais`, sem tratar pastas TXT GRADE/MAPA como acervos sonoros. Códigos próprios de pastas sorteáveis (ex.: `P007`) também funcionam. A escolha é determinística por bloco, horário e posição; dentro do mesmo bloco, evita repetir um arquivo enquanto houver alternativas.
- A aba **ÁUDIOS · 24 HORAS** exibe o nome dos arquivos realmente selecionados para cada código disponível, sem gerar TTS, mover arquivos ou modificar os TXT originais.
- Quando um bloco misturar códigos válidos e pendentes, a mesma aba preserva os nomes dos áudios localizados e destaca em vermelho apenas a posição com problema. As posições saudáveis aparecem como **RESOLVIDO**, mas o bloco inteiro continua impedido de entrar na fila até todas as pendências serem corrigidas.
- Comentários isolados `# PROGRAMA: Nome` definem o programa dos blocos seguintes do TXT; comentários na própria linha `08:00 MUSIC # PROGRAMA: Especial` valem somente para aquele bloco. O nome do programa é usado também na resolução das variáveis TTS, sem alterar o TXT de origem.
- Cadastro e pastas de áudio são consultados por um snapshot somente leitura com cache de até 45 segundos e invalidação ao trocar cadastro/MAPA/acervo. O agendador prepara o snapshot em segundo plano para reduzir travamentos quando o relógio chega a um bloco rígido.
- Preparação manual de blocos TXT com códigos de arquivo únicos, somente após confirmação; bloqueia comandos dinâmicos,
  versões não comerciais ambíguas, arquivos ausentes e horários rígidos não autorizados.
- Pré-escuta separada, com dispositivo e volume próprios.
- Saída auxiliar para disparo independente do arquivo selecionado no acervo.
- Salvamento **somente** em `%LOCALAPPDATA%\CatarinaNative\prototipo.json`.

## Limites deliberados desta primeira etapa

**Não utilizar para transmissão ao vivo.** A base ainda não recebeu testes de
execução real no Windows, testes prolongados de transições, trilhas de fundo,
painéis móveis, integração com TTS, grade TXT/MAPA e recuperação de falhas do
motor. Essas são etapas seguintes, e não funcionalidades concluídas.

Nenhum arquivo da instalação atual, `%APPDATA%\CatarinaAutomacao`, TXT GRADE,
MAPA, cadastro ou MP3 existente é alterado pelo protótipo.

## Requisitos para teste posterior, com aprovação do operador

- Windows 11 e SDK do .NET 10, com ferramentas para WPF.
- Restaurar o pacote NuGet NAudio 3.3.0.
- `dotnet publish Catarina.Native.csproj` pela ação Windows no GitHub, autorizada
  em 7 de novembro de 2026 **somente para o protótipo de testes**.

## Critérios de aceitação para avançar

1. Escutar a saída AR e a pré-escuta em dispositivos diferentes.
2. Inserir, mover, excluir e pré-ouvir sem alterar a transmissão.
3. Passar por arquivos ausentes sem travar a fila.
4. Testar fades, loop e 24 horas contínuas antes de qualquer uso no ar.
5. Confrontar as configurações e a grade atual com a versão nativa antes da migração.

O programa atual continua como referência oficial. A compilação de teste
não substitui ou instala automaticamente nenhum programa.
# Alimentador e agendador TXT (protótipo)

## Continuidade e auditoria de 24 horas

## Simulação temporal de grade (sem reprodução)

- O Diagnóstico de 24h mede a duração real dos MP3/WAV acessíveis, soma os tempos do bloco e estima início/fim através da meia-noite. Usa o relógio nominal dos arquivos TXT e marca adiantamentos/atrasos, lacunas até o próximo horário rígido e cortes por horário rígido.
- **Blocos normais não aguardam seu horário nominal no mecanismo atual**: a simulação considera sequência contínua. O horário com `!` é um limite rígido e pode impor corte ou lacuna. A simulação não inclui crossfade, comandos dinâmicos não resolvidos ou intervenção manual.
- Após arquivo ausente, a estimativa é sinalizada como incerta até um novo horário rígido servir de referência. Não se inventa duração para arquivo que não pode ser aberto.
- O workflow Windows executa automaticamente verificações determinísticas de meia-noite, corte, lacuna, adianto, atraso e duração desconhecida antes de publicar o EXE.
- O ramo `catarina-native-tts-pending` possui uma ação separada para executar testes .NET em Linux, **sem publicar ou compilar um EXE Windows**. Gerar um novo executável permanece uma etapa separada que exige autorização do operador.

- A continuidade não exige uma terceira chave: **PLAY arma** a programação automática quando a GRADE/MAPA estiver habilitada; **STOP desarma**. O relógio rígido continua protegido por seu disparo no horário programado e também respeita o STOP.
- O carregamento de segurança ocorre a cada 12 segundos e também é solicitado quando restam até 3 itens no buffer. Isso reduz a chance de um intervalo, mas ainda não comprova operação *gapless*: não use no ar antes dos testes em Windows 11.
- **Diagnóstico TXT · 24h** lê GRADE e MAPA sem modificar arquivos, verifica os códigos, comandos TTS já cacheados e conflitos rígidos. Mostra blocos prontos/pendentes/conflitantes e permite exportar CSV.
- O diagnóstico pode filtrar por GRADE/MAPA, mostrar apenas blocos com problema e pesquisar por horário, código ou mensagem. O CSV continua incluindo todos os blocos.
- Eventos essenciais de áudio e operação são registrados em `%LOCALAPPDATA%\CatarinaNative\Logs\yyyy-MM-dd.log`. Registro assíncrono; erro ao gravar log não interrompe áudio.
- Ainda faltam testes de duração real, recuperação do áudio atual após queda de energia e programação contínua sem silêncios.

## Estúdio TTS manual

## Comandos TTS nomeados na grade (experimental)

## Campos dinâmicos de locução

- O botão **Dados dinâmicos** no Estúdio TTS permite preencher `{{programa}}`, `{{temperatura}}`, `{{minima}}`, `{{maxima}}`, `{{condicao}}`, `{{artista}}`, `{{musica}}`, `{{ano_lancamento}}`, `{{curiosidade_musical}}`, `{{ultimas_musicas}}` e `{{proxima_musica}}`; `{{data}}` e `{{hora}}` vêm do relógio/schedule.
- O nome do programa no comentário do bloco TXT tem prioridade sobre o campo manual. Os últimos títulos musicais reconhecidos pelo motor e o próximo título na fila são usados quando disponíveis, sem inventar metadados de artistas ou previsão.
- O programa valida todas as substituições antes de gerar; se faltar um campo, o bloco é suspenso com aviso. Em blocos não rígidos, horário/últimas/próxima música não são preparados com mais de dois minutos de antecedência para evitar desatualização.
- Os valores manuais ficam no estado próprio do Catarina Nativo. A previsão do tempo ainda não é obtida automaticamente; o operador precisa atualizar os campos.

- Em **Locutores TTS**, defina nome, modelo, locutor, instrução e texto; use **Salvar como comando da grade**. O sistema cria um código como `@TTS_BOLETIM_RURAL`, que pode ser usado nos TXT e no teste manual.
- **Gerar comando e inserir** prepara o arquivo na hora e coloca a locução na fila, reutilizando o cache quando os dados não mudaram.
- Na programação TXT, a leitura de comandos nomeados é bloqueada enquanto faltar áudio em cache e a opção **Permitir gerar TTS novo automaticamente** estiver desligada. A ativação exige confirmação porque pode consumir créditos.
- As chaves Google/ElevenLabs são disponibilizadas somente na memória do processo via **Ativar chave nesta sessão**, na janela TTS; nunca são gravadas em JSON.
- O agendador rígido exige TTS já cacheado no instante do disparo, e tenta preparar os comandos até 3 minutos antes quando a geração automática estiver autorizada. Se houver erro, bloqueia o bloco incompleto, sem improvisar áudio incorreto.

- Janela nativa de locução com os 30 nomes de voz Google 3.8 e consulta às vozes da conta ElevenLabs (`GET /v2/voices`).
- As chaves são informadas na janela somente para a sessão, sem persistência no cadastro ou estado do protótipo. Não são incorporadas ao executável.
- Para Google 3.8 o retorno é WAV; ElevenLabs retorna MP3. O modelo selecionado e a direção de estilo são incluídos na chave do cache. ElevenLabs não aceita instrução livre separada; o campo é apenas referência salva neste provedor.
- Geração somente ao clicar no botão; áudio idêntico já armazenado no cache não dispara nova requisição. A locução pode ser adicionada à grade ou exportada com nome definido pelo usuário.
- Comandos TTS automáticos na grade ainda não são executados; esta etapa valida primeiro a integração por acionamento manual, tratamento de falhas e cache.

## +HC e checkpoints

- Escolha uma pasta com `0000.mp3`, `0001.mp3` … `2359.mp3` (WAV também é aceito). O código `+HC` pode ser inserido manualmente ou em um bloco TXT.
- A hora certa é resolvida **no instante da reprodução**, evitando anunciar a hora do momento em que a grade foi carregada.
- A fila do protótipo é salva automaticamente a cada 15 segundos para recuperar itens pendentes após fechar ou reiniciar. O áudio que estava tocando não retoma na posição exata após uma queda de energia.
- Entradas inseridas pelo relógio rígido recebem marcação persistente: após reiniciar, um comercial de horário exato só pode **começar** dentro da janela original de 8 segundos. Passado o prazo, os spots pendentes desse corte são descartados com aviso; músicas e blocos normais conservam as regras próprias de recuperação. Se o primeiro spot já começou no horário correto, os demais do mesmo bloco podem terminar depois dos 8 segundos, sem truncamento.
- Se faltar o arquivo exato `HHmm`, o comando gera aviso e é ignorado; não reproduz uma hora errada.

- O alimentador TXT é opcional e acrescenta somente blocos com todos os arquivos resolvidos; limita a preparação a 12 itens na fila e 2 blocos por leitura.
- Um bloco automático pendente, um comando TTS temporariamente indisponível ou um horário rígido não impede o alimentador de verificar os blocos normais posteriores. O bloco incompleto permanece fora da fila, é registrado no diagnóstico e pode ser tentado novamente quando os arquivos forem corrigidos.
- Antes de solicitar TTS à API, o alimentador valida os códigos estáticos (música, comercial e grupo com validade), confere a capacidade da fila e bloqueia o bloco incompleto sem gastar uma nova geração de voz.
- O relógio de horários rígidos (`!HH:MM`) possui um segundo controle opcional, desligado inicialmente, com verificação por segundo e atualização da lista TXT a cada 20 segundos.
- Horários rígidos executam somente blocos integralmente resolvidos, em até 8 segundos do horário indicado; atrasos maiores são sinalizados e não disparados. A entrada força uma transição direta no protótipo.
- Fila com áudio manual (inclusive o atual) impede o corte automático. Códigos dinâmicos não resolvidos permanecem bloqueados; grupos comerciais válidos podem selecionar um áudio por data/horário.
- Os blocos preparados/executados são registrados exclusivamente no estado do protótipo em `%LOCALAPPDATA%\CatarinaNative`. Nada é gravado no TXT/MAPA/cadastro original.
- **Não usar no ar.** Ainda faltam validação de relógio sob carga, testes prolongados de 24 horas e recuperação após falhas de energia.
- Preparação de código para revisão; nenhuma nova compilação Windows ou geração de `.exe` foi realizada nesta etapa.
