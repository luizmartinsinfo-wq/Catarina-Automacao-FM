# REV6.13.16 — desempenho da GRADE, REFRÃO+ e atalhos dos marcadores

Base: REV6.13.15 aprovada pelo operador. Compile com GERAR_EXE_WINDOWS.bat como na revisão anterior; não há executável nesta entrega. Preserve a pasta de dados e as configurações existentes.

## Operação
- Clique na onda do editor: ↑/↓ zoom, ←/→ navegação de 1 s, Shift+setas 5 s, Ctrl+setas 0,1 s. Espaço play/pausa. 1 início útil, 2 fim da intro, 3 mix entrada, 4 mix saída, 5 final útil, I início do refrão, O final, R ouvir/parar refrão. Atalhos limitados à onda para não interferir nos campos numéricos.
- REFRÃO+: prioridade à solicitação do operador, cancelamento da análise automática concorrente, reutilização direta do WAV já preparado. Na edição da playlist, análise automática fica suspensa por 30 s após a última atividade. A primeira geração ainda depende da leitura do arquivo; QAudioDecoder decodifica sequencialmente, mas só converte as amostras do intervalo.
- WAVs novos de refrão recebem fade de entrada de 40 ms e saída de 1 s (limitados para trechos excepcionalmente curtos), com sufixo -F1.wav. Com MIX ativo o perfil próprio de saída sugere 1 s de sobreposição, respeitando barreiras e marcadores individuais de entrada. Não alterar WAV antigo já publicado; para obter o fade em um item antigo, substituir o item futuro por uma nova inserção REFRÃO+.
- Grade/MAPA: reaproveitamento de células comuns ao deslocar linhas; cálculo de previsão agrupado em timer de 90 ms após edição, sem alterar as regras do motor de áudio. Atualizações automáticas do AR continuam síncronas. Evita busca de aliases do Acervo para refrões gerados.
- Salvamento oficial por manifesto continua síncrono, validado e atômico; espelho legado em worker como antes. Diagnóstico PERF_GRADE registra gravação e atualização visual interativas a partir de 100 ms. Não há promessa de eliminar todo atraso sem medir no Windows.

## Testar inicialmente fora do AR
1. Abrir marcadores, testar setas, campos e atalhos; fechar e reabrir para verificar pontos salvos.
2. Inserir um refrão enquanto outra música é analisada. Repetir inserção do mesmo trecho e comparar a demora. Confirmar posição selecionada e duração. Ouvir transição de um refrão novo para música.
3. Arrastar, trocar e excluir itens futuros consecutivamente na GRADE e MAPA; confirmar seleção, rolagem e proteção do NO AR/histórico. Se persistir lentidão, enviar relatório do Monitor de desempenho (Configurações > Diagnóstico) e ocorrencias_v099.log; linhas PERF_GRADE / PERF_PREVISAO ajudam a distinguir gravação, fila, tabela e previsão.

## Validação
9 testes C++ do núcleo aprovados no ambiente Linux sem Qt GUI. Não foi compilada nem executada a interface Windows; reprodução do fade e percepção de velocidade dependem dessa validação.
