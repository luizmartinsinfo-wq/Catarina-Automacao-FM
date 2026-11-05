# Catarina Automação FM · LAB 2M-R4 · Fonte apenas

## O que mudou

- A **mesma área de comerciais** em **Roteiros e grade** agora apresenta os grupos de rodízio e as inserções por horário, sem criar cadastro de pastas paralelo.
- Cada grupo tem código `C000`–`C999`, nome, data inicial/final e ativação.
- Cada arquivo vinculado ao grupo tem data inicial/final, ativação e posição no rodízio. São aceitos arquivos já importados como **Comercial** e textos cadastrados em **Leituras TXT**.
- O MAPA/grade aponta para o grupo pelo `Cxxx`. Na fila, o arquivo concreto é definido previamente e é exibido pelo nome.
- Em cada sucessão de entradas do mesmo grupo, o rodízio percorre os arquivos elegíveis em ordem e evita repetir o último quando houver alternativas.
- As datas são inclusivas; anúncios futuros aguardam, e anúncios/grupos vencidos não são reproduzidos. Um grupo sem itens válidos não improvisa um anúncio fora da campanha.
- TXT de leitura selecionado no grupo mantém a janela de leitura ao vivo e a pausa até o locutor concluir.
- Inserções por horários existentes continuam funcionando. A seleção do áudio da inserção também passa a aceitar um **grupo Cxxx**.
- Os áudios e a versão `LAB 2M-R3` não são apagados nem alterados. Os códigos `Cxxx` individuais continuam aceitos se não houver grupo daquele código.

## Uso

1. Importe os MP3 como **Comerciais** e cadastre as leituras em **LEITURAS TXT**.
2. Abra **Roteiros e grade → Comerciais, rodízio e inserções → + Grupo C000–C999**.
3. Informe o código do MAPA, o anunciante, a validade do grupo; acrescente áudios e/ou leituras e as validades individuais.
4. Salve e use o código `C043`, por exemplo, no MAPA TXT. Se preferir inserções por horário, clique em **Distribuir comercial** e selecione o grupo.

## Observações

- Os TXT precisam estar cadastrados antes de serem incluídos no grupo. A exclusão do grupo não exclui MP3/TXT originais.
- Se um grupo estiver referenciado por horários ou fila, é necessário remover as referências antes de excluí-lo.
- A visualização antecipada poderá ser atualizada quando se alterarem validades/cadastros. Não há geração de EXE nesta revisão.
