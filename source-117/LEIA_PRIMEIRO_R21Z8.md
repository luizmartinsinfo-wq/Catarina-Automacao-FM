# Catarina Automação FM — R21Z8 | sincronização de blocos futuros e itens pendentes

## Correção do teste real

A captura foi feita depois da edição, quando o bloco de 10:00 já estava em execução. **A troca de Ana Castela foi feita quando o bloco ainda era FUTURO**, e a falha não pode ser atribuída apenas ao bloqueio de bloco em execução.

Esta versão testa e corrige também a situação em que um bloco FUTURO tem outras vinhetas com nomes ambíguos. O nome da música que foi identificado corretamente é atualizado por posição, e os outros áudios permanecem; não se exige que o bloco inteiro esteja 100% resolvido.

- Correspondência de arquivo prioriza nome exato, sem extensão; se diferentes caminhos tiverem exatamente o mesmo nome, permanece AMBÍGUO (não se adivinha).
- Itens ainda não executados no bloco atual podem ser atualizados, desde que a faixa NO AR mantenha identidade segura; o histórico nunca muda.
- Nos blocos futuros, áudios com nomes ambíguos permanecem como estavam, enquanto as alterações válidas são aplicadas.
- Em conflito entre TXT e edição manual, ambas músicas permanecem até remoção pelo operador; a leitura sucessiva do TXT não duplica as músicas nem as restaura após exclusão.
- Pendências usam o UID do item original, em vez do índice na lista; itens locais adicionados antes de um áudio não bloqueiam indevidamente todo o bloco.
- O comando ATUALIZAR GRADE AGORA informa casos protegidos e pendências quando acionado manualmente.
- O título da janela foi atualizado para R21Z8 para facilitar a conferência da versão realmente aberta.
- A R21Z8 migra dados da R21Z7 por cópia sem alterar os originais.

## Verificação no Windows

1. Extraia em uma NOVA pasta e execute `GERAR_EXE_WINDOWS.bat` para compilar a GUI Qt6 pelo MSYS2 já instalado.
2. Coloque a saída AR em dispositivo isolado do transmissor.
3. Com outra música NO AR, abra `GRADE/dd-mm-aaaa.txt` e altere uma música de um bloco ainda futuro, mesmo que o bloco possua outra vinheta ambígua.
4. Clique `ATUALIZAR GRADE AGORA`. Confira a nova música na Playlist. O áudio NO AR deve continuar sem interrupção.
5. Repita a leitura; não pode duplicar. Faça outra alteração diretamente na Playlist: os áudios manual e TXT devem coexistir.
6. Repita também dentro do bloco que estiver tocando, **apenas depois** do item NO AR.
7. Se houver falha, envie o `COMPILACAO_WINDOWS_LOG.txt` (compilação) ou print da mensagem exibida pelo botão (execução).

A interface completa deve ser compilada e testada no Windows. O pacote é código-fonte integral; não inclui um EXE pré-compilado.
