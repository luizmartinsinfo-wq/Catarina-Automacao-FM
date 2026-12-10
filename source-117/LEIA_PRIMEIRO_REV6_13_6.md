# Catarina Automação FM — REV6.13.6
Base: REV6.13.5 (forma de onda aprovada). Esta entrega contém fonte, não EXE.

## Regras de programação manual
Configurações > Regras musicais. Valores iniciais: música 180 min, artista/dupla/banda 60 min, pasta e vinheta desativadas (0). Cada valor pode ser ajustado de 0 a 1440. Histórico e programação futura ativados por padrão; comportamento padrão avisa e permite continuar. Alternativas: bloquear ou apenas aviso no rodapé. Não interfere em sorteios automáticos, TXT, MAPA comercial ou itens já no ar. Quando um áudio musical for colocado no MAPA manualmente, aplica-se a mesma regra.

- Identifica mesma música pelo caminho, código cadastrado ou nome Artista - Música normalizado. Reconhece artista/dupla/banda e participações explícitas feat., ft., part. Não adivinha artista de título sem separador. Não lê metadados ID3 nesta versão.
- Horários futuros aproximados, baseados na ordem, duração conhecida e horários dos blocos. Durações desconhecidas têm estimativas provisórias; mixagem, pausas, trilhas e FIXO podem alterar o horário. Não são garantias de separação real. Histórico de regras começa a ser coletado nesta revisão, com última execução por identidade persistida em QSettings; não é retroativo. Histórico de ocorrências tocadas nesta sessão é também usado.
- A pré-validação da edição é feita numa cópia da timeline; se a timeline mudar enquanto o diálogo está aberto, cancela a edição para evitar aplicar fotografia obsoleta. A programação oficial e a transmissão não são alteradas pelo aviso.
- O índice temporário contém apenas chaves relevantes aos itens editados; identidades de áudio em cache limitado. Sem abrir arquivos de áudio para verificar regras.

## Performance
Reaproveita spans quando o desenho da tabela permanece igual, mantém células e horários dinâmicos quando o conteúdo não muda, e tenta inserir/remover apenas uma linha comum quando todo o restante da sequência visual permanece igual e os cartões AGORA/PRÓXIMO não precisam deslocar. Para operações mais complexas usa o fluxo anterior. Regras são consultadas somente em inclusões e movimentos manuais, não nas exclusões. Mantém manifesto oficial síncrono com verificação de integridade e rollback. Não há promessa de tempo de resposta instantâneo; avaliar no Windows. Ainda não há destaque permanente por artista em linhas, sorteio inteligente ou vinhetas pontes automáticas.

## Validação
Cinco testes do núcleo selecionados passaram no Linux, incluindo novas regras, proteção de áudio, vinhetas MAPA, blocos e desempenho. Teste Qt de identidade incluído, mas não executado neste ambiente. Compilação GUI e teste no Windows pendentes. Sem envio ao GitHub.

Compile GERAR_EXE_WINDOWS.bat. Mantenha backup do executável REV6.13.5. Teste fora do AR inicialmente, inclusive conflito com mesma música/artista e cancelamento durante uma transição. Meça o monitor de desempenho e compare os logs PERF_GRADE, especialmente manifesto/espelho/tabela.
