# Catarina Automação FM 1.13.20 — LAB 2M

Atualização do **código-fonte** preparada a partir de uma cópia da LAB 2L. As versões anteriores e os cadastros antigos não foram apagados. **Nenhum EXE foi gerado nesta etapa.**

## Pastas e códigos — cadastro único e limpo

- Novo perfil de dados, separado do LAB 2I/2L: `CatarinaAutomacaoLAB2M` (janela Qt) e `CatarinaAutomacaoLAB2M_Browser` (interface navegador). O primeiro início do novo perfil fica sem pastas, atalhos, códigos de arquivo, comandos TTS ou scripts inteligentes pré-cadastrados.
- A tela `Ajustes > Pastas e códigos` passa a apresentar **um cadastro**: escolha uma raiz **já existente** no computador e registre as pastas desejadas, com nome, tipo de áudio, caminho, visibilidade e código opcional para TXT.
- Selecionar a raiz não cria GRADE, MAPA, MÚSICAS, VINHETAS ou qualquer outra subpasta. Nesta revisão R1, o prefixo **C000–C999** dos nomes dos arquivos comerciais volta a ser reconhecido como código de MAPA. Demais tipos de áudio não recebem códigos automaticamente.
- Um caminho não pode ser cadastrado em duplicidade. O cadastro novo só aceita pastas dentro da raiz escolhida. `Atualizar` examina apenas a pasta cadastrada explicitamente.
- O novo cadastro único alimenta os atalhos do Estúdio e, quando há código manual, a GRADE/MAPA. Ferramentas opcionais para códigos de arquivos individuais e ícones continuam acessíveis em seções recolhidas.
- Os arquivos originais de áudio não são movidos, renomeados nem apagados. O aplicativo ainda mantém **arquivos internos** de configuração, logs, RDS e leitura dentro da pasta de dados isolada; eles não são pastas de mídia criadas na raiz escolhida.

## Botões de vinhetas e disparos

- Em **Editar botão**, a ação **“✕ Excluir conteúdo deste botão”** desocupa somente aquele botão: áudio, rótulo, atalho, LOOP, cor, sequência e saída específica. Não exclui o arquivo do disco nem altera os demais botões.
- Na janela de atribuições dos botões há também **“✕ Limpar”** em cada linha. O espaço fica vazio para configurar outro áudio quando desejar.

## Compatibilidade e limites

- A base anterior não é migrada nem zerada. Para usar arquivos que já estão no computador, selecione a pasta raiz e cadastre cada subpasta desejada neste novo perfil.
- A leitura dos TXT de data/dia da semana e os sorteios antecipados pela GRADE permanecem da LAB 2L. O preenchimento aleatório da fila sem GRADE continua desativado.
- O motor automático não volta a importar silenciosamente arquivos de pastas-padrão antigas a cada ciclo do relógio.
- A janela Qt foi alinhada com o perfil LAB 2M, para não se conectar à base LAB 2I. Ela ainda é experimental e oferece somente um subconjunto das funções da interface completa no navegador.
- Um teste real em Windows com saídas WASAPI, janela Qt e áudio contínuo ainda é necessário antes de usar em transmissão. Nenhum script de compilação foi executado.

## Verificações do código-fonte

- `go test ./...` e `go test -race ./...` passaram.
- `go vet ./...` e `GOOS=windows GOARCH=amd64 CGO_ENABLED=0 go vet -unsafeptr=false ./...` passaram.
- 44 testes JavaScript (`node --test *.test.cjs`) passaram; os dois novos scripts foram verificados com `node --check`.

## Compilação futura, somente com autorização

- `Build-Windows-LAB2M.ps1` / `compilar-windows.cmd` compilam no Windows com Go, Qt 6, CMake e compilador C++ instalados. Esses scripts **podem gerar EXE apenas quando forem executados manualmente**; não foram executados neste pacote.
- O resultado previsto continua sendo um ZIP **portátil**, com janela Qt, motor Go, DLLs e pasta `platforms`, não um instalador.
