# Catarina Automação FM — LAB 2M-R3

Base preservada: LAB 2M-R2 (correção do horário inicial, mantida nesta versão).

## Códigos automáticos

- **Músicas:** M0001, M0002, ...
- **Vinhetas:** V0001, V0002, ...
- **Locuções gravadas:** L0001, L0002, ...
- **Notícias em áudio:** N0001, N0002, ...
- **Trilhas:** T0001, T0002, ...
- **Pastas cadastradas:** P0001, P0002, ... (código do seletor; não cria pasta no Windows).
- **Comandos TTS:** Q0001, Q0002, ... quando o operador deixa o campo vazio.
- **Prompts de IA:** S0001, S0002, ... quando o operador deixa o campo vazio.
- **TXT de leitura:** R0001, R0002, ... quando o operador deixa o campo vazio.

Os comerciais são a exceção **intencional**: continuam adotando o código `C000` a `C999` já existente no começo do nome do áudio. Um comercial sem esse prefixo não recebe código automático.

Todos os códigos ocupam o mesmo espaço de identificação: o sistema rejeita duplicações inclusive entre tipos diferentes, comandos, prompts, leituras e pastas. Códigos anteriormente atribuídos são mantidos; novas sequências são incrementais e persistem após reinício ou exclusão, sem reciclar códigos anteriormente gerados. Os códigos ficam no `cadastro.json`: **nenhum MP3 é renomeado**.

## Atualização de arquivos

1. Escolha uma pasta raiz existente em **Ajustes → Pastas e códigos**.
2. Cadastre somente as subpastas de interesse, sem criação automática de pastas.
3. Ao cadastrar/importar áudio, o código é atribuído imediatamente.
4. Os arquivos adicionados posteriormente em pastas cadastradas entram automaticamente no catálogo na próxima varredura em segundo plano (até aproximadamente 1 minuto), ou imediatamente ao clicar em **Atualizar**.
5. Os códigos aparecem no **Acervo de áudios** e na navegação do Estúdio. Use **Editar áudio** para personalizar um código; o sistema impede conflitos. Se um código referenciado em TXT for mudado, atualize também esse TXT.

## Leituras TXT — pasta `Textos`

Ao salvar a primeira leitura, o programa utiliza `Textos` dentro da raiz de mídia escolhida (cria apenas essa pasta, caso ainda não exista). Enquanto nenhuma raiz foi escolhida, usa `Textos` dentro do perfil privado do aplicativo. Arquivos antigos de `LEITURA` ou `LEITURAS` são **copiados**, preservando o original. Se `Textos` já existir ao escolher a raiz, leituras anteriores são copiadas sem substituir arquivos de mesmo nome.

O código da leitura pode ser digitado na criação ou deixado vazio para que o programa gere `R0001`, `R0002` etc. A leitura permanece editável pela janela TXT ou pelo arquivo correspondente. Mudanças manuais de códigos utilizados por grades TXT devem ser refletidas na grade.

## Garantias e limites

- A R2 continua intacta no projeto; R3 é uma cópia modificada.
- Nenhuma pasta de áudio, código comercial vazio ou lote de exemplos é criado automaticamente.
- **Não há EXE R3 nesta entrega.** O código-fonte foi preparado para teste/compilação posterior com autorização.
- Recomenda-se conferir em Windows o apontamento físico das pastas e a atualização da interface antes de levar ao ar.
