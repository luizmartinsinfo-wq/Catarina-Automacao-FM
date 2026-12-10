# REV6.14.9F — Fade na entrada de blocos FIXOS

Base: REV6.14.9E. Ajuste pontual solicitado pelo operador.

- FIXO rígido (!): fade de saída linear nos últimos 1,8 segundos antes do horário programado; o primeiro áudio do bloco mantém seu volume configurado. O relógio não espera o fade terminar.
- FIXO flexível (~): sem fade se o áudio termina normalmente; com tolerância finita, fade nos últimos 1,8 segundos antes do limite caso ainda esteja em execução. A opção sempre aguardar o fim não antecipa a saída.
- Se o FIXO for cancelado ou o disparo bloqueado, restaura o nível normal. O envelope atua nas rotas da programação AR, sem alterar pré-escuta ou botoneira independente.
- Não há alteração nos filtros, cache, configurações de ganho, horários FIXOS ou mixagem normal. O fade não é crossfade nem adiciona atraso intencional.
- Timer de 100 ms em repouso; 40 ms durante a saída. A precisão audível depende do backend, buffers e carga do Windows. Se a janela já estiver vencida, não espera 1,8 s para disparar.

## Homologação no Windows, fora do AR

1. Extraia em nova pasta e execute GERAR_EXE_WINDOWS.bat. Preserve a 9E.
2. Marque um bloco futuro como rígido e deixe uma música longa tocando. Observe os últimos 2 s e a entrada do bloco.
3. Repita com flexível: uma música que termine dentro da tolerância deve terminar sem fade forçado; outra que exceda a tolerância deve sair suavemente.
4. Verifique o volume do primeiro áudio do FIXO e dos demais blocos após a transição. Confira também cancelamento do FIXO, STOP, streaming e a virada da meia-noite.
5. Confira a saída AR e, se possível, registre o áudio da saída para avaliar a transição real.

Não compilado/testado com Qt no Windows neste ambiente. Sem EXE fornecido.
