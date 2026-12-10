# CATARINA AUTOMAÇÃO FM — REV6.14.9E

Correção pontual sobre a REV6.14.9D: aviso visual de horários FIXOS.

- A barra e o botão LOCALIZAR ficam ocultos até entrar na antecedência configurada (5 minutos por padrão).
- Em Configurações > Playlist e Mapa > HORÁRIOS FIXOS, ajuste a antecedência para 1, 3, 5, 10 ou 15 minutos. Desmarcar Exibir contagem regressiva desativa a barra.
- O último minuto ganha destaque; nos dez segundos finais há alternância visual. A espera real do FIXO flexível continua visível enquanto pendente.
- Um FIXO vencido fora da janela de disparo não impede o aviso do próximo FIXO válido. O registro de ocorrências anterior continua independente.
- Os cabeçalhos rígidos/flexíveis, as regras de disparo e o motor de áudio permanecem inalterados.
- O aviso pode atravessar a meia-noite: por exemplo, um FIXO de 00:00 aparece às 23:55 com antecedência de cinco minutos.

## Teste no Windows
1. Extraia em uma pasta nova; execute GERAR_EXE_WINDOWS.bat. Preserve o executável 9D como reserva.
2. Confira o título REV6.14.9E. Um FIXO de amanhã distante não deve mostrar a barra.
3. Marque um bloco futuro de hoje e teste a antecedência de 1 ou 5 minutos, fora do AR.
4. Confira a barra, o botão LOCALIZAR, a ocultação após o disparo e a espera do flexível.
5. Desmarque Exibir contagem regressiva e confirme que a barra desaparece sem desarmar o FIXO.

Validação em Linux: cinco testes CTest selecionados aprovados, incluindo 39 verificações da nova janela visual. O Qt/Windows não foi compilado nem executado neste ambiente.
