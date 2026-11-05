# Catarina Automação FM — v0.54.0-piloto

Nova função RDS para metadados do player de streaming.

- Cria automaticamente a pasta `RDS` ao lado do executável (com fallback para os dados do usuário em instalações sem permissão de escrita).
- Mantém um único arquivo `RDS/musica_atual.txt` em UTF-8, sem cabeçalhos, contendo `ARTISTA - música`.
- Atualiza na confirmação do início da música na programação principal, nunca por simples seleção, pré-escuta ou disparo rápido.
- Identifica os intervalos comerciais pelo tipo de bloco, inclusive quando a primeira inserção é uma vinheta.
- Exibe uma mensagem personalizada nos comerciais, com campo próprio em Ajustes → RDS e opção de desativar.
- Não altera os decks, transições, refrões, carimbos, a fila, as saídas ou o player do streaming. O software de streaming deve ser configurado para ler esse caminho fixo.

Verificações: `go test ./... -count=1` e verificação de sintaxe JavaScript. O executável Windows ainda deve ser testado no equipamento da rádio antes de ser utilizado no ar.
