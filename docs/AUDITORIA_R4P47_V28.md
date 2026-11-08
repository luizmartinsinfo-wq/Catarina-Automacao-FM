# Catarina Automação FM — auditoria R4P47 × nativo V28

**Data da revisão:** 08/11/2026  
**Natureza:** comparação estática de código e telas; não substitui teste no estúdio, com Windows 11, dispositivos de áudio e acervo real.  
**Fontes de revisão:** ZIP `Catarina_Automacao_FM_R4P47_Codigo_Fonte.zip` fornecido pelo Luiz (backend Go e interface `web/`); branch nativo `catarina-native-r4p47-v28-operator-src` (C#/WPF, serviços e testes).

## Resultado executivo

O nativo V28 avançou nas **24 horas contínuas de GRADE/MAPA**, sinalização visual, seleção, destino de arrasto e alterações de blocos futuros. O mecanismo de áudio nativo e o isolamento de saídas também estão presentes. Entretanto, **não existe equivalência funcional completa** com a R4P47: o estúdio antigo possuía módulos livres, recursos de operação, edição de áudio, locução e administração comercial que ainda faltam ou só existem parcialmente em C#.

**Regra operacional:** não colocar o nativo no AR até validar em hardware real as passagens de horário, cortes rígidos, comerciais, vinhetas, TTS, travamentos e recuperação. A R4P47 estável deve permanecer disponível para retorno. **Nenhum EXE foi produzido nesta auditoria.**

## Legenda

- **Implementado:** há código/controles correspondentes; não equivale a homologação em estúdio.
- **Parcial:** uma parte da função foi migrada; falta comportamento importante.
- **Pendente:** o recurso antigo não está funcional na interface nativa examinada.
- **Validar:** há implementação, mas comportamento/latência exige teste real.

## 1. Layout e operação do Estúdio

| Recurso da R4P47 | Nativo V28 | Situação / diferença concreta | Prioridade |
| --- | --- | --- | --- |
| Painéis livres (reprodução, mixer, fila, acervo e botões) | **Parcial** | R4P47: arrastar, redimensionar nas bordas, cadeado, salvar/restaurar posições e atalhos. V28: 3 colunas redimensionáveis, player e topo fixos; sem painel independente nem cadeado. | Alta |
| Player principal, decks, forma de onda | **Parcial** | V28 mostra última/no ar/próxima e forma de onda; editor de busca direta no gráfico e refinamentos da R4P47 ainda não estão demonstrados. | Média |
| VU estéreo no topo | **Parcial** | V28 mostra barras L/R simples; R4P47 tinha VU analógico e personalização. Confirmar calibração pré-fader e medição na placa de AR. | Alta |
| Relógio e cartões de estado | **Parcial** | V28 tem relógio, execução, próximo áudio e indicador de pausa estático. R4P47 calculava tempos para próxima pausa, bloco/fila e próximo horário; clima local dinâmico. | Média |
| Identidade visual / logo personalizável | **Parcial** | O novo tema está mais uniforme, mas não reproduz todas as opções antigas de logo e disposição. | Média |
| Botões de transporte PLAY/PRÓXIMO/STOP | **Implementado; validar** | Há handlers C# e interface. Garantir confirmação de Stop, retomada segura e nenhuma perda de áudio. | Crítica |
| Botão **+ PAUSA** na fila | **Pendente** | O botão `＋ PAUSA GRADE` está explicitamente `IsEnabled="False"` no XAML; a R4P47 tinha pausa inserível/arrastável, com retomada por PLAY. | **Crítica** |
| Fade GRADE, volumes e mutes | **Parcial** | Faders AR, grade, botões, pré-escuta, auxiliar e fade estão presentes; os faders visuais VOZ/TTS e TRILHA estão desabilitados. | Alta |
| Saídas independentes AR/botões/pré-escuta | **Implementado; validar** | Rotas independentes no C#. Verificar troca de placas, mute de AR sem afetar pré-escuta e comportamento após reconexão. | **Crítica** |
| Botões de disparo rápido | **Implementado; validar** | 1–3 colunas, cor, nome, atalhos, loop, arrastar arquivo, parar botões e saída dedicada existem. Validar sobreposição simultânea e loops longos. | Alta |
| Menu reiniciar interface/encerrar | **Parcial** | R4P47 possui comandos próprios para reiniciar UI preservando engine e encerrar com confirmação. A interface nativa é diferente; verificar fechamento seguro e processos residuais. | Alta |

## 2. GRADE, MAPA e edição da fila

| Recurso | Nativo V28 | Situação / diferença concreta | Prioridade |
| --- | --- | --- | --- |
| Leitura de TXT GRADE e MAPA | **Implementado; validar** | Leitor por dia/data, integração com cadastro e reprodução existem. Validar arquivos reais, ausência de código e troca meia-noite. | **Crítica** |
| Programação contínua de 24 horas | **Implementado; validar** | V28 mostra blocos e áudios além do trecho atualmente carregado na fila. Precisão dos horários estimados requer testes com durações reais. | Alta |
| Identificar musical vs. comercial | **Implementado** | Cartões GRADE em tons verde/azulado; MAPA em âmbar, com faixas e cabeçalhos distintos. | Alta |
| Destacar **NO AR**, **PRÓXIMO** e selecionado | **Implementado** | NO AR em vermelho; próximo em azul; seleção em amarelo com faixa explicativa. Verificar atualização ao vivo sob uso constante. | Alta |
| Indicar onde soltar ao arrastar | **Implementado** | Linha e legenda amarelas de inserção após o item destino. Verificar lista rolando/arrasto prolongado. | Alta |
| Arrastar, subir/descer, excluir itens já enfileirados | **Implementado; validar** | Há handlers de edição da fila. Confirmar que o item corrente e os blocos rígidos não são alterados indevidamente. | **Crítica** |
| Arrastar, subir/descer, excluir em bloco TXT futuro | **Implementado; validar** | V28 aplica alterações operacionais a blocos ainda não protegidos, no mesmo bloco. Os TXT oficiais permanecem intactos. | Alta |
| Salvar edição futura e restaurar TXT | **Implementado** | Journal atômico local, aplicação controlada, detecção de conflito com GRADE/MAPA externo e retorno ao original. | Alta |
| Inserir arquivo do acervo após item futuro | **Parcial** | A R4P47 permitia inserir arquivos específicos, inclusive por 2 cliques. V28 só oferece edição de **códigos** no rascunho futuro; MP3 avulso sem código não entra ainda no bloco TXT por arrasto. | **Alta** |
| Fixar arquivo sorteado de pasta | **Pendente / confirmar** | R4P47 possuía escolha persistente de arquivo sorteado; V28 conserva lista de códigos, mas não a escolha exata de arquivo `chosenTrackIds`. | Alta |
| Ativar/desativar bloco inteiro preservando lugar | **Pendente** | A R4P47 incluía controles por bloco. V28 alterna itens já na fila, sem mesmo comando para um bloco futuro inteiro. | Alta |
| Calendário, navegar por data/hora | **Parcial** | R4P47 tinha calendário, ontem/hoje/amanhã e localização de blocos. V28 exibe visão contínua de 24h e navegação limitada por hora; não há mesmo navegador de datas. | Média |
| Visualização estendida 48/72h | **Pendente** | R4P47 injeta opções 48 e 72 horas via `queue-calendar.js`; V28 enfatiza 24h. | Média |
| Preservar seleção/posição ao atualizar | **Parcial; validar** | V28 sinaliza seleção e posição de inserção; validar se não pula/rola ao editar futuros e durante refresh da fila. | Alta |
| Estimativas de duração e ocorrências | **Implementado; validar** | V28 inclui resumo horário, áudio a áudio, busca e ocorrências do código; checar cálculos de previsão. | Média |
| Horário rígido, MAPA prioritário e meia-noite | **Implementado; validar** | Há política nativa de cortes e testes de cenários; exigir simulação de dia inteiro com mudança de hora. | **Crítica** |
| Recuperação de erros/arquivos ausentes | **Parcial; validar** | V28 possui políticas de falha e atomicidade, mas ainda falta ensaio real de desligamento da placa, código ausente e reinicialização. | **Crítica** |

### Proteções específicas da edição V28

1. A edição futura vive em registro local separado dos TXT oficiais, com gravação atômica.
2. Só se aplica ao **bloco futuro compatível** e é recusada perto da entrada no AR (margem de 1 minuto para fluxo normal e 4 minutos para horário rígido).
3. Alteração no caminho/códigos/atributo de horário rígido da origem externa gera **conflito**, com preferência ao TXT oficial até revisão.
4. Registro de operações corrompido é preservado e bloqueia automaticamente a reprodução afetada, sem sobrescrevê-lo.
5. V28 não faz mesclagem automática de duas edições concorrentes; o operador pode restaurar o TXT e refazer o ajuste.

## 3. Acervo, locução, campanhas e ferramentas

| Recurso da R4P47 | Nativo V28 | Situação / diferença concreta | Prioridade |
| --- | --- | --- | --- |
| Acervo, pastas rápidas, busca, pré-escuta | **Parcial** | Há explorador nativo com atalhos e busca na pasta, seleção e pré-escuta separada. Histórico de navegação, modos de exibição e pesquisa global antigos não têm paridade completa. | Média |
| Pré-escuta do refrão / corredor do áudio | **Pendente** | R4P47 possuía módulos específicos de refrão e waveform; nativo oferece pré-escuta comum. | Média |
| Editor de áudio (ganho, IN/OUT, prévia de trecho) | **Pendente** | O editor da R4P47 preservava arquivo original e salvava parâmetros por áudio. Não há editor equivalente no C# analisado. | Alta |
| Carimbo / vinheta sobre música | **Pendente** | R4P47 tinha ponto de entrada, volume de carimbo e redução do áudio base; não identificado no nativo. | Média |
| Vinheta seca, transição curta; crossfade musical | **Parcial; validar** | Engine nativa possui transições e análise de silêncio. É necessário ensaio para garantir vinheta SEM fade de ganho e música com crossfade configurado. | **Crítica** |
| Trilhas e beds em LOOP | **Parcial; validar** | Loop existe nos botões e na fila; equalização/ducking de trilha durante TTS não está finalizada. | Alta |
| TTS Gemini, ElevenLabs, vozes salvas | **Parcial** | Há janela TTS com escolha de motor, carregar vozes ElevenLabs, instrução, comandos e cache. Não há paridade demonstrada de perfis/rotina automática, nem ajuste da trilha TTS na interface principal. | Alta |
| Pré-gerar TTS ao inserir, não repetir | **Parcial; validar** | Serviços de cache, pré-geração e retry existem no código. Precisa simular comando inserido + replay + falha de rede e confrontar a R4P47. | **Crítica** |
| Prompt rápido em janela independente | **Parcial** | V28 usa janela TTS separada, mas não oferece o conjunto de comandos rápidos e editor contextual da R4P47. | Média |
| Hora Certa +HC (banco HHMM) | **Parcial; validar** | Há serviço de banco de hora e botão no Estúdio; confirmar 0000–2359, escolha de origem/voz e fallback em minuto ausente. | Alta |
| Leitura TXT ao vivo com controles de trilha | **Pendente** | A R4P47 tinha ferramentas de leitura; não há equivalência completa no estúdio nativo. | Alta |
| Locutor Inteligente e drops automáticos | **Pendente** | Botão de navegação está desabilitado no C#. R4P47 tinha perfis, pesquisa/contexto e modo por intervalo de músicas. | Alta |
| Notícia, clima e conteúdo dinâmico | **Pendente / parcial** | R4P47 possuía módulos dedicados de clima/conteúdo; não foi identificado fluxo completo na V28. | Média |
| Cadastro comercial C000–C999 | **Parcial** | Leitor de cadastro legado existe; painel completo de cadastro, versões, validade e edição comercial da R4P47 não foi portado. | Alta |
| Roteiros/salvar modelos/agendar | **Parcial** | A V28 se concentra no TXT futuro, sem o editor completo dos modelos de programa da R4P47. | Alta |
| Histórico, relatório/export M3U | **Pendente** | Histórico é botão desabilitado; exportação e telas antigas ainda precisam de portabilidade. | Média |
| RDS, temas e ajustes de visualização | **Pendente / parcial** | R4P47 possuía telas/scripts dedicados; a configuração nativa ainda é mais restrita. | Média |

## 4. Ordem recomendada de implementação

### V29 — Operação básica de estúdio (mais urgente)

1. Implementar **PAUSA na grade**, fixa e arrastável, com retomada por PLAY e testes de horário rígido.
2. Finalizar inserção de MP3/código do acervo após item selecionado na **fila e nos blocos futuros**, com destino visível e preservação de posição.
3. Adicionar ativar/desativar **bloco comercial/musical completo**, sem alterar sua posição, e esclarecer prioridade em blocos já preparados.
4. Garantir scroll/seleção estáveis durante refresh automático, operação de arrasto longo e centralização manual T.
5. Concluir indicadores de próxima pausa, próximo bloco, previsão e VU calibrado.

### V30 — Interface fiel e ferramentas do locutor

1. Restaurar **5 módulos livres**, redimensionáveis, com cadeado e salvamento da disposição.
2. Melhorar waveform e pré-escuta (inclusive **refrão** e arranque rápido).
3. Abrir comandos de Hora Certa e prompt em **janelas independentes**, com fechar/voltar claro.
4. Implementar editor de áudio, ajustes de vinheta/carimbo e leitura TXT.

### V31 — Ferramentas completas e serviços

1. Consolidar geração imediata do TTS, ElevenLabs, cache, presets e beds com controle de volume.
2. Portar cadastro comercial, templates de programas e agendamento.
3. Implementar Locutor Inteligente, histórico, RDS e ajustes remanescentes.

## 5. Plano de homologação antes de transmitir

| Cenário | Critério de aprovação |
| --- | --- |
| 24h GRADE/MAPA com TXT real | Mesma sequência e separação de comerciais; contagens, prioridades e datas corretas. |
| Horário rígido e meia-noite | Corte pontual sem duplicar nem perder blocos; dia seguinte correto. |
| Vinheta em transição | Entrada seca, sem afundar ou aumentar volume; passagem curta e limpa. |
| Música em transição | Crossfade de ~2s, sem estalo, com análise de silêncio quando ativa. |
| Geração TTS ao inserir | Começa preparação sem esperar chegar sua vez; não repete trabalho de áudio já preparado. |
| Falha de TTS/Internet | Interface recuperável, erro explícito, próxima música segura; nenhuma trava permanente em GERANDO. |
| Saídas de AR, pré-escuta e botões | Separadas mesmo com mute do AR, loops e disparos simultâneos. |
| Reordenar selecionado e soltar | Linha de destino acompanha o ponteiro; item fica na posição escolhida sem salto da tela. |
| Editar bloco futuro no limite | Não altera áudio já preparado nem quebra bloco rígido; conflito exibido. |
| Faltando arquivo/placa desconectada | Fallback previsível, log de erro, retomada sem colocar bloco parcial no AR. |
| 12h de reprodução contínua sem operador | Consumo estável de memória, sem perda de som, fila ou UI. |
| Encerrar e reabrir | Recupera configurações/rascunhos íntegros, sem processos duplicados; nunca toca silenciosamente bloco conflitante. |

**Conclusão:** V28 é um avanço real da grade nativa, mas ainda não substitui a R4P47 em todas as funções. A prioridade correta é fechar as lacunas de **PAUSA**, inserção na programação, operação segura e layout modular antes de ampliar funcionalidades secundárias. A próxima geração de EXE deve ser pedida explicitamente ao Luiz após validar o código e o pacote planejado.
