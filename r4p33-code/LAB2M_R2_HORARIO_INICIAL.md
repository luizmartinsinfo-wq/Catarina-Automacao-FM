# Catarina Automação FM — LAB 2M-R2

Correção do posicionamento inicial da GRADE/MAPA ao **abrir o programa**.

- A comparação dos blocos agora usa o minuto do relógio, em vez de considerar um bloco de `18:00` vencido porque o programa abriu às `18:00:10`.
- O programa compara a distância entre os blocos próximos e o horário atual. Um bloco **recém-passado** pode ser escolhido quando for o mais próximo (tolerância de até 15 minutos para trás).
- Exemplo: às **18:01**, o bloco de **18:00** pode ser carregado antes de outro de **19:00**.
- Exemplo: às **18:04**, se existir um bloco **18:05**, ele terá prioridade sobre **18:00**, porque está a apenas 1 minuto.
- Quando a distância empata, o próximo horário futuro tem prioridade.
- Blocos muito antigos são descartados na abertura: não se volta muitas horas na programação.
- Blocos **rígidos** (`!HH:MM`) já vencidos não são antecipados nem disparados atrasados. Eles continuam obedecendo ao minuto exato.
- A regra só vale no **primeiro carregamento**. PAUSA para entrevista mantém a fila pendente; o relógio normal não reabre blocos já passados por causa desta alteração.
- Mantidas as demais correções da LAB 2M-R1: pastas em cadastro único, exclusão de áudio dos botões, reconhecimento C000–C999 para comerciais.
- O novo código continua usando a mesma base de dados isolada da LAB 2M, sem apagar configurações anteriores.

Verificação: `go test -race ./...`, `go vet ./...`, análise para Windows e 44 testes JavaScript passaram.

**Nenhum novo EXE foi gerado** nesta revisão; exige autorização para compilação.
