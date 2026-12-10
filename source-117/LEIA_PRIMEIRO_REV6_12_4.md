# Catarina Automação FM — REV6.12.4 PLAYLIST PERFORMANCE

Base: REV6.12.3. Objetivo: reduzir a latência das edições manuais da GRADE/MAPA, especialmente EXCLUIR, SUBIR/DESCER e arrastar/soltar. Esta revisão é incremental; não muda o motor de reprodução nem o protocolo oficial do JSON diário.

## Alterações
- A validação de uma geração anterior do diário agora restaura os blocos em lote: valida data, tipo, identidade global, duração e ordem, sem copiar toda a playlist a cada bloco. Mantém a verificação SHA-256 dos dias e do estado geral, a rejeição de conflito entre gerações e a publicação atômica do manifesto. O espelho legado também continua sendo escrito.
- Exclusão, subir/descer, arrastar interno/externo, inserção de arquivos pelo seletor e pausa manual: o bloqueio de gravação não espera mais até três segundos por outro processo. Em caso de disputa ou falha, a edição é recusada e a ordem anterior permanece. A sincronização externa permanece suspensa após uma falha de gravação, conforme a proteção anterior, até um salvamento bem-sucedido. Repita a ação depois de resolver a disputa. Nenhum arquivo de áudio é apagado.
- A tabela reserva todas as linhas visíveis em uma única operação estrutural, em vez de inserir linha por linha. Ainda reconstrói a janela visível quando necessário; não é uma substituição por um modelo virtual nem atualização diferencial completa.
- Não reaplica a mesma folha de estilos da tabela ou dos cartões. Durante arraste, só solicita redesenho do indicador se o destino mudar. A validação de arquivo no disco ocorre ao soltar, não a cada movimento do mouse. A posição do drop continua resolvida por IDs da linha/bloco.
- Cache das fontes de marcadores e mixagem usadas na previsão VISUAL: uma alteração de ordem não relê todo o catálogo ou os arquivos de configuração se seus horários de modificação não mudaram. Edição explícita de marcadores invalida esse cache. O motor de áudio mantém suas leituras e proteções anteriores.
- Corrigida referência a iterador invalidado quando vários arquivos são inseridos pelo seletor.
- Diagnóstico: operações de salvamento bem-sucedidas ou reconstruções que atingirem 250 ms registram PERF_GRADE em ocorrencias_v099.log, junto da pasta de dados da programação. SALVAR informa manifesto/espelho; VISUAL informa fila de pré-carga, marcadores, tabela e previsão. Envie as linhas PERF_GRADE se ainda houver atraso perceptível. Uma operação bloqueada no disco pode não gerar log até terminar.

## Validação executada
19 testes selecionados de núcleo C++ no Linux (Release), todos aprovados. O novo teste cobre 74 blocos e 2.884 itens, ordenação estável, equivalência de IDs e conteúdo, rejeição de identidades duplicadas, data/duração inválidas, recusa de sobrescrita de timeline ativa e proteção do NO AR em movimentação/exclusão. A medição isolada mostrou cerca de 14,2 ms para a carga anterior bloco a bloco e 0,79 ms em lote nesta máquina; não é uma medição da latência completa de edição nem uma garantia no Windows.

## Compilação e teste no Windows
1. Faça backup da instalação e dos dados da rádio. Extraia em uma pasta nova e execute GERAR_EXE_WINDOWS.bat. Nome previsto: dist\\CatarinaFM_R21Z18F_REV6_12_4_PLAYLIST_PERFORMANCE.exe.
2. Antes de instalar no ar, teste com uma cópia dos dados e saída AR isolada. Exclua faixas futuras próximas e distantes, mova dentro e entre blocos, arraste do acervo, insira vários arquivos, teste seleção e rolagem. Confirme proteção do histórico e do item NO AR. Verifique que a ordem persiste após reabrir e sincronizar TXT, inclusive com dois blocos editados.
3. Confirme cartões AGORA/PRÓXIMO, duração de blocos, marcadores, mixagem, TTS, cinco saídas, streaming e grupos personalizados do Acervo. Teste também com a programação em STOP e em execução. Observe CPU, memória e disco e compare a latência antes/depois com os mesmos dados.

## Limites
Qt 6.8 e o compilador Windows não estão disponíveis aqui: interface, binário, persistência Qt em execução real e reprodução não foram compilados/testados neste ambiente. A gravação oficial ainda é síncrona por segurança; não foi introduzida fila assíncrona de alterações. O prefetch ainda pode reconciliar a fila em uma alteração de revisão. O protocolo de armazenamento ainda grava gerações completas. Não se promete resposta instantânea; os novos registros ajudam a localizar o próximo gargalo. Não substitua a versão em uso antes da validação local.
