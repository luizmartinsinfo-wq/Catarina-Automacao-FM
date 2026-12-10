# Catarina Automação FM — R21Z7 | mesclagem TXT + operador

## A regra corrigida

Se o operador alterar uma posição FUTURA diretamente na Playlist e o TXT diário também for editado nesse mesmo bloco, **nenhuma alteração elimina a outra**.

Exemplo: bloco 10:00 originalmente com A. O operador substituiu A por B na interface. O TXT mudou A para C. Após sincronizar, a Playlist terá **B e C**; os dois só saem por exclusão explícita do operador. O comando **ATUALIZAR GRADE AGORA** força a conferência sem parar o AR.

- Alterações do TXT em blocos futuros sem edição manual continuam atualizando normalmente.
- Blocos com edições do operador fazem mesclagem: um áudio novo no TXT é ADICIONADO, sem eliminar o áudio do operador.
- Releituras a cada 30 s não duplicam áudio já importado; uma exclusão manual não reaparece se o TXT não mudou novamente.
- Bloco NO AR e histórico nunca são modificados pela sincronização.
- Grade e Mapa semanal continuam aceitos; geração TXT diário por nomes e vírgulas permanece.
- Assinaturas de ocorrências por bloco do TXT são armazenadas e verificadas junto do manifesto diário, esquema 4. Dados de esquema 3 da R21Z6 são aceitos e migrados ao primeiro salvamento.
- Na migração de um plano antigo com edições manuais, se ainda não existe referência confiável para aquele bloco, o Catarina preserva tudo. Ao clicar **ATUALIZAR GRADE AGORA**, oferece uma confirmação para somar os áudios do TXT ao bloco sem remover os do operador. Nesse primeiro caso, como não existe a referência anterior, o aviso explica que algum áudio excluído na versão antiga pode voltar — a decisão fica com o administrador.
- Quando o fingerprint da fonte anterior está comprovadamente idêntico, a R21Z7 constrói a referência inicial e dispensa essa confirmação.
- O clique manual não sai silenciosamente quando faltam o arquivo diário, o acervo ou algum pré-requisito: apresenta o motivo. A atualização automática continua por padrão a cada 30 segundos.
- As alterações de músicas nos blocos futuros fazem o **AirMixSession** atualizar os decks ainda não iniciados; o NO AR continua e não perde a posição. As pré-cargas de áudio já iniciadas não podem ser interrompidas pela edição.
- Teste também a inserção de uma faixa no começo do horário, mantendo as existentes: as músicas subsequentes não devem ser duplicadas.

## Como testar

1. Extraia esta versao em pasta nova e execute `GERAR_EXE_WINDOWS.bat`.
2. Use uma saída AR isolada do transmissor.
3. Em um bloco musical FUTURO do dia, substitua uma música na interface.
4. Abra `GRADE/dd-mm-aaaa.txt` e substitua a faixa da MESMA posição por outra.
5. Use **ATUALIZAR GRADE AGORA**: o botão deve exibir uma mensagem com quantidades. Se este é o primeiro teste migrando de R21Z6, pode aparecer uma pergunta de mesclagem para blocos sem histórico de origem.
6. Verifique que os dois áudios coexistem. Repita a leitura: não deve duplicar. Apague um deles manualmente e confira que não volta.
7. Verifique que a música NO AR não é interrompida.

**Validação:** núcleo compilado no Linux, 57 testes passaram, incluindo casos de conflito, replay, exclusão manual e proteção de NO AR. A interface Qt6/Windows precisa da compilação no PC da rádio. Sem EXE Windows pré-compilado neste pacote.
