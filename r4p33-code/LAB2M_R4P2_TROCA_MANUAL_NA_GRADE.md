# Catarina Automação FM — LAB 2M-R4P2

## Troca manual da próxima música durante a reprodução

- Corrige o bloqueio duplo que ocorria ao desativar ou excluir blocos da grade: o editor já é protegido pela transação WASAPI de `change('queue')`.
- Antes de alterar a fila, consulta o próximo áudio realmente reservado pelo motor WASAPI/Qt. Uma reserva ainda não conhecida pela tela é liberada com segurança antes de mover, excluir ou inserir músicas.
- Mostra reservas recebidas do motor Qt diretamente na grade, mesmo antes da próxima atualização completa, sem duplicar a linha.
- Evita reconstruir toda a interface duas vezes ao liberar a próxima música para uma edição.
- Preserva as linhas visíveis enquanto um áudio está sendo arrastado, adiando a reconstrução da grade até o fim do gesto.
- Mantém o áudio atual em execução; alterações não fecham nem reiniciam a saída OFICIAL.
- Se a transição da faixa já começou, rejeita a edição daquela faixa com aviso e preserva a reprodução.

Os testes automatizados verificam a liberação antes da edição, a integridade da sessão no ar, a visualização sem duplicações e a ausência de bloqueio duplo.

**Limite de verificação:** a responsividade real do mouse e as corridas de último milissegundo exigem teste no Windows com WASAPI; nenhum EXE foi gerado.

Esta revisão contém apenas a correção de edição manual da grade. Agenda de falas, TTS antecipado, rodízio de trilhas e reparo da virada de meia-noite continuam no planejamento posterior.
