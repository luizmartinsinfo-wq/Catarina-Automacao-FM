# Catarina Automação FM — R21Z10 — Origem TXT vs Operador

## Erro reproduzido nas capturas da R21Z8

O operador alterou **somente a GRADE/dd-MM-aaaa.txt**, sem editar a Playlist.
O Catarina exibiu bloqueios de histórico e pediu autorização para **mesclagem aditiva**,
conservando a música original e a nova. Isso estava errado.

## Comportamento corrigido

- TXT alterado, Playlist igual ao TXT anterior (baseline verificado): **SUBSTITUI** a música original, mesmo se houver marca de edição manual herdada.
- Operador editou só a Playlist: sua alteração é preservada.
- TXT e operador mudaram **a mesma posição**: mantêm-se as duas músicas até exclusão manual.
- Mudanças em posições diferentes: o TXT atualiza somente as posições alteradas por ele, sem duplicar músicas que estavam intactas na Playlist.
- Áudios pendentes/ambíguos permanecem os anteriores, sem bloquear as posições válidas quando há associação segura.
- No AR e histórico continuam imutáveis. A duração do comando HORA CERTA continua computada sem interromper o ETA.
- Sem fotografia TXT anterior (legado): **não presumir** conflito. O botão Atualizar GRADE Agora apresenta escolhas: **USAR TXT (SUBSTITUIR)**, **MESCLAR COM PLAYLIST**, **MANTER COMO ESTÁ**. A escolha é necessária apenas quando a origem não pode ser comprovada.
- A atualização automática de 30 s usa a comparação de origem quando ela existe. Não substitui blocos de origem desconhecida sem consentimento.

## Atenção à transição de versões

Se uma versão anterior já duplicou incorretamente o áudio antigo e o novo, o programa não pode apagar silenciosamente um dos dois sem saber qual era intencional: limpe a duplicação anterior por edição explícita em uma versão de teste e confira o novo fluxo com uma nova alteração do TXT. Nunca sobreponha a instalação no ar.

## Windows

Extraia em uma pasta nova. Execute `GERAR_EXE_WINDOWS.bat`. Saída esperada após compilação bem-sucedida: `dist/CatarinaFM_R21Z10_ORIGEM_TXT.exe`.
O núcleo tem testes C++; interface Qt6 e áudio devem ser validados no Windows isolados do transmissor.
