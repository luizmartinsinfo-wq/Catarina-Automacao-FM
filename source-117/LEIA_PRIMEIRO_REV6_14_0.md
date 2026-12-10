# REV6.14.0 — Estabilidade: primeira rodada
Base exata: REV6.13.17A. Sem novos recursos de operação e sem alterar o motor de áudio, carimbos, refrões, temas, marcadores ou regras de mixagem.

## Mudanças
- Janela da playlist: cálculo por blocos e offsets, sem vetor temporário de todos os itens. Mantém foco, histórico, horizonte, durações úteis, blocos vazios e consulta manual.
- TXT de comprovação: pool exclusivo de baixa prioridade, no máximo uma tarefa executando e uma pendente; tarefas pendentes antigas substituídas pela fotografia salva mais recente. O arquivo oficial não entra nessa fila. O fechamento continua esperando a gravação pendente.
- JSON diário: datas verificadas uma vez por dia, interseção dos IDs pelo menor conjunto e índice das assinaturas TXT construído uma vez por transação/leitura. Mesmo esquema 4, mesmos hashes, bloqueio, verificação de todos os arquivos anteriores, manifesto anterior e publicação atômica do manifesto. Nenhuma alteração no formato persistido.
- Evita previsão periódica concorrendo com a atualização de previsão já agendada após edição.
- Diagnóstico PERF_GRADE SALVAR agora separa preparar, verificar e escrever, e informa se a geração não mudou. Permite localizar custo do disco ou serialização sem desativar proteção.
- BAT e PowerShell apontam para CatarinaFM_R21Z18F_REV6_14_0_ESTABILIDADE.exe. Testes adicionais incluídos no script MSYS2.

## Validação real
Linux, C++20, Release, CATARINA_BUILD_GUI=OFF: compilação completa dos alvos disponíveis e 100/100 CTest aprovados. Novo teste compara 2500 cenários com o algoritmo anterior. Benchmark local sintético, 10080 itens e 2000 consultas: 457,006 ms antes, 44,3582 ms depois (apenas cálculo da janela, não tempo total da interface; resultado varia por máquina).
Qt 6.8 e Multimedia não disponíveis no ambiente. Testes Qt, interface Windows, saídas físicas, operações reais de disco e ensaio de 24h pendentes. Não foi gerado EXE. O teste Qt de repositório agora inclui dois dias e verifica que o segundo permanece intacto.

## Testar em Windows
1. Preserve a versão anterior e faça backup dos dados. Compile pelo GERAR_EXE_WINDOWS.bat em pasta separada; não substitua a instalação em uso antes de testar.
2. Em saída AR isolada, faça várias edições seguidas da GRADE e MAPA: arrastar, excluir, inserir, mover entre blocos; confira seleção seguinte e retorno após 30 s.
3. Confira refrão+, fade e carimbo em áudio original; teste o avanço da faixa em execução, transições e reprodução contínua.
4. Verifique configurações, histórico e reabertura da programação; aguarde TXT de comprovação após edição. Rode por 24 h antes de homologar.
5. Se houver demora: Configurações > Diagnóstico > Monitor de desempenho. Copie relatório e envie ocorrencias_v099.log (linhas PERF_GRADE e PERF_PREVISAO). Não desative validações para acelerar.
