# CATARINA AUTOMACAO FM — REV6.12.5 — VINCULOS E TRANSICOES

Base: REV6.12.4 PLAYLIST PERFORMANCE. Nenhum arquivo de configuracao da radio incluido ou substituido.

## Correcao
- A GRADE respeita o ID original das vinhetas ja sorteadas, mesmo quando o vinculo cadastral mudou para outra pasta VINHETA ativa. O caso GERAL -> VINHETA tambem e recuperado quando o journal identifica a ocorrencia.
- O comando historico VHT, sem escolha fixada, pode recuperar somente vinhetas registradas com codigo automatico preservado VHT + seis digitos. Pastas VINHETA ainda cadastradas mas sem nenhum vinculo usam o mesmo criterio de prefixo. Se nao houver evidencia suficiente, permanece pendente; nao usar qualquer vinheta por aproximacao.
- Arquivos realmente ausentes, desvinculados sem destino ativo ou com assinatura alterada continuam protegidos. Rodizio comercial e comandos especiais nao foram liberados.
- O digest de origem inclui a revisao do resolvedor para uma nova conferencia segura da programacao TXT. As protecoes do NO AR, historico, conflitos de edicao e baselines permanecem.
- A pre-carga inicial conserva o prefixo de audios validos, mesmo quando o proximo arquivo nao e legivel ou TTS nao esta pronto. Nao pula antecipadamente comandos, comerciais ou PAUSA/FIXO. A falta real de arquivo ainda pode causar intervalo na transicao; nao se garante audio sem silencio.
- Mantidas as otimizacoes de desempenho anteriores, as cinco saidas, streaming, TTS e layout.

## Instalar e testar fora do ar
1. Fazer backup dos dados da instalacao (catalogo, pastas, selecoes, marcadores, GRADE, MAPA e programacao). Nao excluir ou recadastrar vinhetas.
2. Extrair este pacote em pasta nova e executar GERAR_EXE_WINDOWS.bat. O executavel identificado fica em dist/CatarinaFM_R21Z18F_REV6_12_5_VINCULOS_TRANSICOES.exe.
3. Com a saida de AR isolada do transmissor, abrir a nova versao usando uma copia dos dados existentes. Conferir o cadastro da pasta e a atualizacao da GRADE. Se necessario, usar ATUALIZAR GRADE AGORA; conflitos de edicao exigem conferencia, nao sobrescrever automaticamente.
4. Testar musica -> vinheta -> musica e conferir o arquivo reproduzido, marcadores, ausencia de salto e tempo de transicao. Se um bloco antigo continuar pendente, enviar o registro de ocorrencias AUDIO_AUSENTE e o diagnostico de sincronizacao, alem do codigo da vinheta e da pasta.

## Validacao
13 testes selecionados do nucleo C++ aprovados (RESULTADO_TESTES_REV6_12_5.txt). O teste antigo de renomeacao VHT foi atualizado para verificar a nova regra: conservar exatamente a escolha fixada; o caso de pasta removida sem destino valido continua pendente. O teste novo simula transferencia, journal persistido, codigo individual, staging, sincronizacao com NO AR, janela de pre-carga e arquivos ausentes/alterados. Testes sem decodificacao real de audio. Interface Qt, EXE e transicoes reais no Windows ainda nao validados.
