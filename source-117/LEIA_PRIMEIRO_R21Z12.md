# CATARINA AUTOMACAO FM R21Z12 — GRADE SEM DUPLICACAO

## Erro corrigido
Ao trocar um audio e apagar uma vinheta em GRADE/dd-mm-aaaa.txt,
nao acrescentar copias de todas as faixas seguintes. A conciliação agora
segue as faixas que nao mudaram como ancoras (LCS), sem presumir que
indice e identidade sao iguais apos remocao.

## Blocos ja contaminados por versoes anteriores
Em Ajustes > Playlist e Mapa, escolha **RESTAURAR BLOCO FUTURO PELO TXT**,
selecione somente o bloco duplicado e confirme. Isso recria apenas esse
bloco conforme a fonte TXT e pode remover insercoes manuais anteriores.
Uma copia com data e hora do JSON operacional fica preservada.
Nao restaura o bloco NO AR nem historico.

## TXT/PLAYLIST simultaneos
Se um operador realmente mudou uma musica na Playlist e o TXT mudou
essa mesma posicao, ambas permanecem. Uma exclusao em TXT desloca indices:
a deteccao de edicoes simultaneas exige ancoras de audio, nao numeracao.

Em bloco legado sem historico de origem, nao oferecer MESCLAR automaticamente;
USAR TXT ou MANTER; se nao houver correspondencia segura de arquivo ambiguo,
o bloco nao sera modificado.

## Validacao
Os testes do nucleo podem ser executados com CMake/CTest;
a interface Qt6 e o player precisam ser compilados e testados no Windows.

## IMPORTANTE
Nao substituir a versao que opera a transmissao antes da validacao com
saida AR isolada. Use GERAR_EXE_WINDOWS.bat no Windows 11 com MSYS2/Qt6.
