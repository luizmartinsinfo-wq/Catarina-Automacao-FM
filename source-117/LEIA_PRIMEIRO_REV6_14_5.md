# CATARINA REV6.14.5 — Verificação e diagnóstico

Base: REV6.14.4. Sem alteração de schema 5, mixagem, motor de áudio, proteção NO AR ou regras da programação.

- Verificação de todos os arquivos SHA-256 do manifesto conhecido em até duas tarefas simultâneas (uma thread adicional e a thread chamadora; sequencial com menos de 8 dias, um processador lógico ou falha de criação do worker). Não pula arquivos, não confia somente em data/tamanho e recusa a transação diante de qualquer erro. Leitura em blocos de 256 KiB por tarefa, mantendo limite de 32 MiB por arquivo, checagem de arquivo/link/tamanho e leitura completa. O carregamento de uma geração desconhecida continua pelo caminho completo anterior.
- Manifesto oficial, bloqueio entre processos, conflito de revisão, backup anterior e gravação atômica continuam obrigatórios e síncronos. Não foi introduzido journal assíncrono.
- Espelho TXT: movimenta a fotografia para a tarefa em vez de copiar o vetor inteiro pela segunda vez. Não muda o conteúdo exportado.
- Monitor: novas medições de cartões AGORA/PRÓXIMO, cache de marcadores, preparação TXT e agendamento de backup. Em atrasos do temporizador >=250 ms, registro PERF_INTERFACE no histórico com picos de rotinas medidas desde o heartbeat anterior (>=20 ms); não somar e não interpretar como prova causal. O histórico pode não explicar travamentos externos ou rotinas ainda não medidas.
- Identificação da versão e scripts de compilação atualizados. Cache da REV6.14.4 e seus limites preservados. Não se alterou a política de aquecimento inicial.

## Validação
104/104 testes C++ do núcleo em Linux Release, CATARINA_BUILD_GUI=OFF. Inclui teste da distribuição paralela (0 a 366 dias, erros em cada índice, exceções, fallback sequencial explícito) e do monitor por janela. Teste Qt do repositório ampliado para 18 dias e corrupção de mesmo tamanho em ambos os grupos, a executar no Windows via BAT. Qt não está disponível no ambiente de origem; a integração Qt, desempenho real e áudio precisam de homologação. Nenhum EXE ou instalador fornecido. Não há garantia de atingir 50 ms; a leitura paralela pode não acelerar em HD ou rede, e os picos de interface ainda não têm causa comprovada.

## Uso
Faça backup integral dos dados, mantenha a 6.14.4 e extraia esta revisão em pasta separada. Compile com GERAR_EXE_WINDOWS.bat, que executa os testes selecionados antes de publicar o EXE. Teste fora da saída AR oficial: arrastar, excluir, inserir, reiniciar, conferir GRADE/MAPA, sincronização TXT, reprodução e transições. Após teste contínuo, compare o Monitor e as linhas PERF_GRADE e PERF_INTERFACE no histórico. Não apague gerações ou manifestos manualmente.
