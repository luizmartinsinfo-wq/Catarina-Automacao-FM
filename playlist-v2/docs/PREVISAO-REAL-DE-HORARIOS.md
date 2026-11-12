# Catarina Playlist V2 — previsão de horário real (ETA) de cada áudio

Esta implementação **não altera o Estúdio**, o player, TTS, botões, layout ou o EXE da revisão 8.5.6. O componente `ContinuousEtaForecast` é **somente leitura**.

## O que significa o horário mostrado

- `PREV. 14:37:25` = início **calculado**, não horário TXT. Ponto de partida: relógio atual + **tempo útil restante do áudio NO AR** medido pelo motor.
- `≈ 14:37:25` = estimativa com intervalo de incerteza. A dica detalhada mostra os limites `entre ... e ...` e o motivo.
- `PREV. 14/11 14:37:25` = início previsto em outro dia. Nenhum limite artificial de 4/6/24 horas: a mesma projeção percorre toda a playlist fornecida, inclusive após a meia-noite.
- `TXT 17:00:00` = **horário rígido nominal**, não garantia de execução real. Somente quando a integração comprovar que o motor impõe esse relógio é permitido usar `HardClockForecastPolicy.EnforcedByEngine`.
- `APÓS PAUSA` / `APÓS LEITURA` / `APÓS TRILHA` = o começo de uma PAUSA/trilha/leitura pode ter previsão, mas **seu fim manual impede determinar o horário do próximo áudio**, a menos que o motor informe uma retomada/limite real.
- `HORÁRIO INDEFINIDO` = falta duração/arquivo/TTS ou o AR está parado. Nunca usar uma duração fictícia apenas para preencher a tela.

## Dados obrigatórios na integração

1. **Motor do AR (fonte oficial)**: estado PLAY/PAUSA/STOP, ID único do áudio NO AR e **restante útil medido**, atualizados continuamente (por exemplo, a cada segundo); início real quando conhecido.
2. **Fila efetiva (ordem oficial)**: todos os itens pendentes na sequência que será tocada, inclusive inserções manuais, trilhas, PAUSAS e comerciais já preparados; a fila prevalece sobre o TXT. Não descartar um item por ter horário nominal antigo.
3. **Plano V2 já reconciliado**: apenas itens futuros **após o cursor real**, identificados pelo GUID permanente; nunca ler e reproduzir todo o dia novamente. MAPA → GRADE para horas iguais, conforme o núcleo.
4. **Metadados de áudio**: duração efetivamente reproduzida de cada arquivo, com início/fim útil do Analyzer, limites de erro e se é música sujeita ao crossfade; o mesmo código pode existir em dois arquivos com IDs distintos.
5. **Transições**: duração real de crossfade configurada; vinhetas, comerciais e outros itens que entram secos não recebem sobreposição fictícia. Quando a transição real não está confirmada, ampliar a margem em `TransitionJitter`.
6. **Horários rígidos**: relógio nominal e política realmente aplicada pelo motor. Se essa política não estiver comprovada, não publicar ETA como horário real depois do ponto rígido.
7. **Monotonicidade**: cada atualização da tela carrega `(PlaylistRevision, ObservationSequence)` e snapshots atrasados nunca substituem previsões mais novas.

## Limites e segurança no AR

O valor é uma **previsão contínua**, recalculada com o relógio real, as durações restantes e as edições do operador. Mesmo com arquivos medidos, ninguém pode garantir segundos exatos várias horas à frente quando há intervenções manuais, live, TTS sem duração, cortes ou mudanças externas do Grade/Mapa. Esses casos são indicados como condicionais.

O novo cálculo não efetua `Play`, `Stop`, reordenação, escrituras na fila, edição de TXT ou alteração na UI. Ele devolve `ForecastEntry` e `ForecastClockFormatter` para a **mesma estética dos cartões existentes**. A integração real com WPF e o motor do AR ainda não está concluída; nenhum novo EXE foi gerado.

## Testes

`dotnet run --project playlist-v2/tests/PlaylistCoreV2.EtaAcceptance/PlaylistCoreV2.EtaAcceptance.csproj -c Release`

O CI da ramificação V2 exige `PLAYLIST_V2_ETA_FORECAST_OK`, além dos testes de integridade do diário, concorrência, TXT original, fila observada e cartões estáveis. Testa duração real, sobreposição musical, comerciais secos, PAUSA, LEITURA, trilha em loop, TTS sem duração, fila pendente, horários rígidos e projeção **49+ horas** à frente após dois cruzamentos da meia-noite.