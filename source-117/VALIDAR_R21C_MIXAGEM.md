# R21C - MIXAGEM AUTOMATICA SEM FADE

## O que mudou
- Base R21B mantida, com dados separados no Windows (nome de app R21C).
- Mixer usa a categoria do audio **que esta terminando**, nao a do proximo.
- Todo audio reproduzivel participa do encaixe, inclusive entre GRADE/MAPA e dentro do MAPA.
- Marca individual de MIX SAIDA do atual ganha; na ausencia dela, MIX ENTRADA do proximo ganha; senao, tempo do perfil individual ou categoria do atual.
- INICIO UTIL e FINAL UTIL sao preservados. Sem fade-in/out ou ducking.
- MIXAGEM AUTOMATICA ativa por padrao; confirmar o primeiro teste uma vez.
- PAUSA, leitura TXT e FIXO permanecem barreiras operacionais. Mini-playlist LEITURA/TXT permanece independente.
- Configuracoes da R21B nao sao editadas: a R21C importa copia do acervo e da programacao. Salva copia do JSON de mixagem antes da migracao.

## Teste primeiro com AR desconectado do transmissor
1. Verificar cabecalho R21C no programa.
2. Em Ajustes > MIXAGEM, confirmar: MÚSICAS 5 s, VINHETAS 2 s, COMERCIAIS 2 s (se a R21B tinha tempo individual positivo salvo, ele e preservado; ajuste na central para mudar).
3. Inserir MUSICA (180 s) > VINHETA (8 s) > MUSICA. Verificar a vinheta entrar 5 s antes do fim util; musica seguinte 2 s antes do fim util da vinheta, sem mudanca de volume.
4. Testar MUSICA > MAPA > COMERCIAL > VINHETA > MUSICA; conferir sobreposicao e volumes.
5. Abrir MARCADORES de um audio, definir inicio util/final util, MIX SAIDA e MIX ENTRADA. Verificar prioridade e persistencia ao reiniciar.
6. Confirmar que uma PAUSA/TXT/FIXO nao recebe transicao antecipada atravessando a barreira.
7. Simular passagem de spots curtos: quando o overlap supera a duracao util de um arquivo, o planejador o limita para preservar ordem; confiro o limite na telemetria.
8. Se houver erro, enviar COMPILACAO_WINDOWS_LOG.txt / tela e relatorio do caso.

Nao afirmar validacao de audio fisico sem teste no Windows com Qt6.
