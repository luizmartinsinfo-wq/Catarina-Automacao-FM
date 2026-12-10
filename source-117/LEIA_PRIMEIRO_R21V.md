# CATARINA AUTOMAÇÃO FM — R21V

## Atualização principal: horário de entrada + duração por item

- Cada item comum da Playlist mostra **HORÁRIO PREVISTO** no início (à esquerda), **NOME** no centro e **DURAÇÃO** no fim (à direita).
- No painel estreito (inclusive 160 px), os dois tempos aparecem na primeira linha do item (entrada à esquerda / duração à direita), com o título logo abaixo. O campo ESTADO é ocultado nessas larguras para não cortar os tempos. A informação de estado permanece na cor, no tipo de item e nos cartões destacados.
- Os cartões AGORA e PRÓXIMO continuam dentro da Playlist, com duração à direita e identificação do horário no início da apresentação.
- O horário de entrada é **ESTIMATIVA**, recalculada pelo andamento da programação, marcadores e MIX. Não substitui a hora fixa dos blocos FIXOS.
- Os cartões PRÓXIMA PAUSA e PRÓXIMO BLOCO também exibem o horário civil previsto, além do tempo restante.
- Para PAUSA manual, TRILHA aguardando avanço, leitura TXT de duração indeterminada e áudios sem duração disponível, as horas posteriores podem aparecer como **—**, em vez de um horário incorreto.
- Uma PAUSA e uma MINI PLAYLIST não são duração fixa de áudio: a coluna de duração mostra **—**; o status especial está no nome e no destaque visual.

## Compilação no Windows

1. **Extraia o ZIP inteiro** em uma pasta nova, sem substituir R21U.
2. Execute `COMPILAR_E_ABRIR_R21V.bat` com MSYS2 MINGW64 e Qt 6 já configurados.
3. Primeiro teste em máquina de homologação ou com a **saída AR desconectada do transmissor**.
4. Confira no painel normal: início HH:mm:ss | nome | duração mm:ss.
5. Reduza a Playlist até 160 px; horário e duração devem permanecer visíveis na linha superior e o nome embaixo.
6. Teste PAUSA próxima, prévia em bloco comercial, ajustes de marcadores MIX, trilha em loop, MINI PLAYLIST e troca de música durante a transmissão.
7. Aumente novamente a largura e confirme que a disposição retorna a uma linha.
8. Teste arrastar/soltar, exclusão por Delete e centralização automática.

Os áudios e os cadastros da R21U **não são alterados**. A R21V importa cópia de configurações e programação da R21U ao abrir pela primeira vez.

## Validação técnica realizada

- Testes automatizados do núcleo C++: 49/49 aprovados em Linux (incluindo a nova projeção de horários).
- Verificação estrutural das posições horário/nome/duração, adaptação estreita e identificação de versão.
- **Não há Qt 6 GUI de desenvolvimento neste ambiente**. A compilação Qt e o comportamento visual/áudio precisam de validação no Windows antes de colocar no ar.
