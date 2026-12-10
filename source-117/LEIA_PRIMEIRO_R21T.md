# CATARINA AUTOMAÇÃO FM — R21T (CADASTRO DO ACERVO PREMIUM)

## O que mudou

- **Cadastro do Acervo redesenhado** conforme a referência visual aprovada: cabeçalho premium, navegação lateral, cartões de Informações Principais, Exibição na Biblioteca e Prévia Visual, ícones de categorias e faixa de ações.
- A tela **Pastas e áudios** mantém as ferramentas que já existiam: atualizar uma pasta, mudar seu código, mudar local, personalizar ícone, desvincular, pesquisar/editar código de áudio e abrir Marcadores.
- A tela de cadastro agora aceita **nome de exibição personalizado**, ícone, **cor de destaque**, **ordem dentro da categoria**, exibição com ícone normal ou compacto e visibilidade da pasta. Os metadados são aplicados à Biblioteca operacional.
- **Personalizar pasta existente**: na aba Pastas e áudios, selecione a pasta e clique PERSONALIZAR (ou dê dois cliques); atualize nome, cor, ícone, ordem e visibilidade. Código, categoria e caminho continuam protegidos nessa edição e têm ações próprias na lista de pastas.
- Pastas registradas permanecem no formato estável original (`pastas_cadastradas_v1.txt`); dados de personalização ficam separados nas preferências da nova versão. Nenhum MP3/WAV é movido, excluído nem renomeado pelo cadastro.
- Estúdio, motor AR, Playlist, centralização, botoneira, barra R21S, atalhos e mini playlist não foram alterados por esta revisão.

## Compilação local

1. Extraia a pasta `CATARINA_R21T_COMPLETA` em uma nova localização, **sem substituir a R21S**.
2. Execute `COMPILAR_E_ABRIR_R21T.bat`. O script usa sua instalação MSYS2/Qt6 local e não instala pacotes automaticamente.
3. O EXE separado será `dist/CatarinaFM_R21T_ACERVO_PREMIUM.exe`.
4. Se houver erro, envie o arquivo `COMPILACAO_WINDOWS_LOG.txt` da pasta nova.

## Dados da versão anterior

No primeiro uso, a R21T procura os cadastros, dados e preferências da **R21S** antes das versões anteriores. Ela cria suas **próprias cópias**, sem alterar as versões antigas. Se já existir programação própria da R21T, a importação não a substitui.

## Verificações feitas

- 48/48 testes automatizados do **núcleo C++**, com interface desabilitada, aprovados no ambiente de preparação.
- A interface Qt6/Windows, as interações visuais e a aplicação das cores precisam ser compiladas e testadas no PC da rádio; não foram homologadas neste ambiente.
- Teste com a **saída AR isolada** antes de abrir o app numa transmissão ativa.
