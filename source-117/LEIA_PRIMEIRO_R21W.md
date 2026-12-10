# Catarina Automação FM — R21W (TRILHA / PAUSA / LAYOUT)

**Projeto C++/Qt6 completo**, a partir da base R21V. Esta versão usa pasta de dados e executável independentes; procura importar primeiro a programação e os cadastros da **R21V**, sem modificar os arquivos da versão anterior.

## Correções desta versão

1. **Próxima parada operacional**: o cartão superior considera **a primeira PAUSA ou TRILHA** na ordem da GRADE, em vez de procurar apenas a próxima PAUSA. A legenda alterna entre `PRÓXIMA PAUSA` e `PRÓXIMA TRILHA`.
2. **Horário da TRILHA**: mostra a contagem regressiva e o horário civil previsto em que a TRILHA *começa* a tocar. O cálculo vem da mesma projeção da Playlist, considerando duração restante e MIX, quando conhecido.
3. **Loop manual**: após a entrada da TRILHA, o cartão mostra `TRILHA NO AR / EM LOOP / AGUARDANDO PRÓXIMO`. A programação posterior (inclusive PAUSA) permanece sem horário previsível até a ação do operador.
4. **PAUSA silenciosa**: continua segurando a sequência até o comando de continuar. Não há mudança no motor de reprodução, no volume, nos marcadores ou nas regras da GRADE.
5. **Linha de TRILHA**: a duração é identificada como `LOOP`, mas o horário previsto de entrada permanece na primeira coluna.
6. **Layout**: valores, rótulos e horários dos quatro cartões superiores centralizados; barra de ícones distribui a largura disponível; espaços verticais abaixo da barra reduzidos para que os módulos PLAYLIST, BIBLIOTECA e BOTÕES/LEITURA possam começar mais acima.

## Teste recomendado no Windows

- Extraia este pacote em pasta nova. Não sobrescreva R21V.
- Execute `COMPILAR_E_ABRIR_R21W.bat` com MSYS2 e Qt 6 já configurados.
- Desconecte o AR da transmissão antes do teste.
- Inicie uma GRADE em que exista uma TRILHA em loop seguida de uma PAUSA. Confirme que `PRÓXIMA TRILHA` mostra **a hora em que entra**, mesmo sendo um loop.
- Quando a TRILHA entrar, verifique `EM LOOP`. Não deve pular sozinha.
- Após `PRÓXIMO`, confirme que as previsões voltam a ser calculadas quando a programação volta a ter durações determinadas.
- Teste uma PAUSA sem TRILHA antes dela; o cronômetro da PAUSA deve permanecer normal.
- Experimente a barra personalizada com ícones pequenos/grandes e os módulos redimensionados. Confirme legibilidade e ausência de barras cortadas.

## Validação

- Testes do núcleo C++ compilados e executados em modo **Debug (assertions ativos)**: **50/50 aprovados**.
- Foi corrigida a expectativa de 1 ms do teste legado `PlaylistForecastR21V`, preservando a regra do MIX de manter ao menos 1 ms do próximo áudio após a sobreposição.
- **A interface Qt 6 e o áudio físico ainda NÃO foram compilados/testados no Windows neste ambiente.** A validação operacional continua necessária.
