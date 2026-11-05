# LAB 2M — Revisão R1: códigos de MAPA C000 a C999

Regra de operação restaurada conforme solicitação de Luiz Antônio Martins:

- Ao cadastrar uma pasta existente do tipo **Comerciais**, o programa lê o início do nome de cada arquivo de áudio.
- Se o nome começar com `C` mais exatamente **três dígitos** (`C000` até `C999`), esse prefixo se torna o código daquele comercial na GRADE/MAPA.
- Exemplos: `C000 Abertura.mp3` → `C000`; `C043_Cresol.mp3` → `C043`; `c999 encerramento.wav` → `C999`.
- `C1000.mp3` **não** é um código automático válido dessa regra. Um arquivo sem esse prefixo continua sem código automático, mas pode receber um código manual.
- Códigos repetidos ou reservados não são atribuídos a dois itens; ajuste os nomes/cadastros conflitantes.
- Não se cria uma lista vazia de mil códigos. Cada código corresponde a um arquivo de comercial efetivamente registrado no catálogo.
- Os códigos das músicas, vinhetas, trilhas e locuções continuam **sem geração automática** no perfil manual. Pastas e atalhos também não são criados.
- Apenas arquivos dentro de pastas cadastradas pelo operador entram no catálogo. Os arquivos TXT e os áudios originais não são modificados.

Esta revisão mantém os caminhos de dados `CatarinaAutomacaoLAB2M` (Qt) e `CatarinaAutomacaoLAB2M_Browser` (EXE com navegador), sem zerar o que o usuário já tenha cadastrado na LAB 2M. A fonte anterior `work-v2m` foi preservada.

Validação: `go test -race ./...`, testes JavaScript e verificações estáticas, incluindo alvo Windows, passaram. Nenhum novo EXE foi gerado nesta revisão.
