# CATARINA AUTOMAÇÃO FM — REV6.14.6 — FONTE EXPERIMENTAL

Base: pacote REV6.14.5 fornecido pelo operador. A identidade do aplicativo (QSettings) e os formatos de GRADE/MAPA não foram alterados. Nenhum EXE Windows foi produzido nesta sessão.

## Ajustes presentes no código
- Botoneira: seletor global Simultâneo / Um por vez no rodapé das três abas. Padrão mantém comportamento simultâneo anterior. O modo exclusivo atua no caminho comum dos cliques, atalhos e cadeias automáticas, somente nos players da botoneira. Ao trocar o modo com vários áudios em andamento, preserva o primeiro encontrado na ordem das abas; os demais param. As preferências persistem.
- TTS: cartões com largura flexível, duas colunas, sem barra horizontal. Textos longos ficam abreviados com reticências em colunas estreitas; nome completo permanece no tooltip. Menu de contexto: cor do programa (ou individual para comandos avulsos), restaurar cor, escolher/remover ícone. Dados visuais em QSettings, sem reescrever o JSON do produtor.
- Banco de ícones: importação de PNG/ICO/JPG e outros formatos suportados pelo Qt instalado, inclusive SVG se plugin presente. No Windows, importação de DLL/ICL/EXE por Extração de Ícones do Shell (ExtractIconExW), seleção paginada. Ícones importados são copiados como PNG de até 128x128 em AppDataLocation/icones_personalizados; cache de 256 ícones. Não executar DLLs ou EXEs escolhidos.
- Acervo: menu de contexto individual para imagem e trilha. Configuração vinculada a caminho absoluto normalizado (insensível a maiúsculas no Windows), preservada ao substituir o conteúdo mantendo caminho e nome. Mini-ícones 16x16 na playlist e cartões AGORA/PRÓXIMO; preferência individual, pasta cadastrada, tipo padrão. Não muda altura nominal da linha. Ícones dos resultados de pesquisa podem não refletir imediatamente a configuração até repopulação.
- Trilha individual: padrão atual, sem trilha, herdar programa ou arquivo fixo; ganho em dB, introdução/finalização em ms e loop. Usa o ProgramBackground existente para os itens da GRADE/MAPA (via direta e callbacks da mixagem) e pré-escuta da playlist. Regras TTS existentes mantidas. Não grava/mistura destrutivamente o áudio original.

## Limitações e pontos de homologação
- Ambiente Linux sem Qt 6.8+ e sem Windows: interface, importação DLL, reprodução física, integração Qt Multimedia e build Windows não foram compilados/testados nesta sessão. Os 104 testes existentes de núcleo C++ foram executados; não cobrem os novos controles GUI.
- Trilha individual ainda não integrada aos disparos independentes da botoneira nem à pré-escuta direta do Acervo. Pré-escuta do item pela playlist utiliza o caminho existente de BG.
- A fila de mixagem em execução pode precisar ser reconstruída em teste isolado para incorporar novas introduções; não foi adicionada invalidação do planejamento em tempo real por mudanças no BG. A previsão de horários e as durações efetivas com introdução/finalização ainda precisam de validação específica; não homologar no AR antes disso. Evite editar propriedades do arquivo em execução.
- O loop desligado limita o BG a uma execução; não garante preenchimento de notícias mais longas. Testar retomada após pausa.
- Ícones importados no AppData precisam ser incluídos no backup/transferência manual; integração com backup automático não implementada nesta revisão.
- Não foram introduzidos novos testes específicos para a interface nem para a política de trilhas. Não houve teste de regressão de desempenho com as novas imagens/configurações. Medir antes de colocar no ar.

## Roteiro de teste Windows (fora do AR)
1. Fazer backup de configurações, GRADE/MAPA, arquivos e EXE anterior. Extrair em pasta separada; não sobrescrever a instalação em produção.
2. Executar GERAR_EXE_WINDOWS.bat somente quando autorizado. O executável identificado será CatarinaFM_R21Z18F_REV6_14_6_AJUSTES.exe. Não usar simultaneamente com a instalação de produção que compartilha configurações/dados.
3. Testar botoneira: alternar abas, disparar por clique/atalho, testar cadeias automáticas, loop e PARAR; confirmar áudio da GRADE preservado. Alternar modos e reiniciar.
4. Testar TTS: estreitar/alargar, verificar acesso aos cartões, cores por programa, comandos avulsos, filtros e arrastar; reiniciar.
5. Importar ícones PNG/ICO e uma DLL; testar persistência mesmo após remover fonte externa, precedência arquivo/pasta, cartões e altura das linhas. Medir desempenho.
6. Usar três notícias na mesma pasta, com trilhas distintas, testar substituir áudio pelo mesmo nome, volume, introdução, finalização, loop, sem trilha e herança. Testar GRADE/MAPA automática, disparo pela playlist e pré-escuta. Confirmar não sobreposição indevida, previsão e continuidade do AR; não considerar a versão pronta se falhar.
