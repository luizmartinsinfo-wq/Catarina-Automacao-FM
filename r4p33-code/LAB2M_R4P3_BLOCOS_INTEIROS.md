# Catarina Automação FM — LAB 2M-R4P3

## Exclusão, desativação e restauração de blocos

- **Desativar:** retira os itens pendentes da reprodução, conserva a posição do bloco na grade e apresenta somente um cartão compacto com a opção **Restaurar**.
- **Excluir:** retira os itens pendentes e tira o bloco da grade operacional. A recuperação fica em uma única seção recolhida, **Recuperar blocos excluídos**.
- **Restaurar depois de já ter começado:** reaproveita exatamente os itens ainda não tocados no momento da desativação, com os mesmos IDs e escolhas de áudio; não repete o início do TXT nem sorteia tudo novamente.
- **Não duplicar:** caso a programação já tenha recolocado um bloco, a restauração não insere outra cópia.
- **Não altera arquivos:** GRADE/MAPA TXT e arquivos MP3 continuam intactos; os estados valem apenas para a grade da execução.
- **Áudio no ar:** a música/comercial que já está tocando não é cortada por uma alteração no restante do bloco. Editar a fila continua protegendo a reserva WASAPI como no R4P2.

Testes automatizados de interface confirmam a grade sem cartões de blocos excluídos, a seção de recuperação e o cartão compacto de desativação. Testes Go foram acrescentados para a restauração da posição e para o cenário de bloco parcialmente executado; precisam ser executados em ambiente com Go instalado, não disponível no ambiente de edição atual.

**Nenhum EXE foi gerado.** A responsividade e o comportamento de última hora devem ser verificados no Windows com o motor WASAPI assim que o executável for autorizado.
