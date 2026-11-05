# Catarina Automação FM 1.13.20 — LAB 2L

Código-fonte de laboratório, separado da versão LAB 2K. **Nenhum EXE foi gerado nesta etapa.**

## Grade mais compacta

- Os rótulos MUSICAL, COMERCIAL e LOCUÇÕES ficam em uma faixa **vertical à esquerda** das músicas, sem gastar uma linha inteira para cada cabeçalho.
- Linhas de áudio pendente mais baixas: o nome e o tempo estimado permanecem em destaque; detalhes secundários ficam acessíveis ao operador.
- Clique na faixa vertical para ver informações e as ações daquele bloco. Desativar, excluir e começar em um ponto da fila continuam obedecendo às permissões existentes.
- Blocos TXT futuros também usam sinalização lateral, cabeçalhos compactos e menu de ações recolhido.
- **Não foram modificados** os arquivos TXT existentes, os códigos cadastrados, a ordem de execução nem os áudios originais.

## Sorteio apenas quando há instrução na GRADE

- O antigo preenchimento aleatório de uma fila vazia (`AutoFill`) está desativado, inclusive em instalações com essa preferência salva. O servidor recusa requisições antigas `autoEmpty`.
- Os comandos **MUSICA**, **VINHETA** e **códigos de pastas** dentro do TXT continuam escolhendo automaticamente um arquivo real, **na preparação da fila**.
- A escolha e o identificador do áudio ficam na entrada da grade. Quando esse arquivo ainda não foi catalogado, a pasta é examinada por tarefa em segundo plano e o nome real aparece antes do PLAY.
- `/api/take` não faz novo sorteio no momento da transição. Se o arquivo escolhido desaparecer ou a escolha continuar indisponível, sinaliza o áudio ausente para o mecanismo de avanço, sem substituir por música de outra pasta.
- A proteção de `onlyMusic` mantém vinhetas e pastas não musicais aguardando o fim da música durante pré-transição.
- A busca de arquivo TXT pela **data** (por exemplo `01-11-2026.txt`) e, na ausência dele, pelo **dia da semana** (por exemplo `DOMINGO.txt`) permanece conforme a etapa anterior.

## Menus com X sempre visível

- O título, o botão **X** de fechar e a barra superior dos diálogos de edição ficam fixos no alto, mesmo que o operador role todo o formulário.
- Inclui **Editar botão 1**, editores de grade, roteiros, áudio e outros formulários com cabeçalho padrão. Janelas flutuantes especializadas mantêm seu comportamento próprio.

## Testes e limitações

- Regressões Go adicionadas para pré-seleção em nova pasta, fila vazia com preferência antiga e proibição de sorteio tardio.
- Testes antigos de `AutoFill` foram atualizados para as novas regras (agora um fluxo que não esteja presente na GRADE não cria áudio).
- Revisão Windows/Qt e teste de longa duração **ainda precisam ser realizados no computador de teste** depois que houver autorização para empacotar um executável.
- As pastas de dados LAB 2I do Windows foram preservadas para não perder os cadastros de laboratório anteriores. A instalação original de transmissão não deve ser substituída.

## Compilação futura (somente após autorização)

- O projeto inclui o script `Build-Windows-LAB2L.ps1` e um fluxo manual GitHub Actions. Eles **não foram executados** durante a entrega do código-fonte.
- A cópia anterior LAB 2K permanece íntegra fora desta pasta.
