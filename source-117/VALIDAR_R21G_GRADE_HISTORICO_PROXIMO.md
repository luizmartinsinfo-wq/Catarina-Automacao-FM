# Validação R21G — Grade, histórico e Próximo manual

**Pré-requisito:** saída AR dedicada, fora da transmissão ao vivo, no Windows/Qt 6.

1. Abrir `COMPILAR_E_ABRIR_R21G.bat`; conferir `R21G` no título. Evitar executar o EXE da R21F por engano.
2. Conferir cartões AGORA e PRÓXIMO: sem repetir esses mesmos dois arquivos na lista. O restante continua na ordem da playlist e os itens ainda têm menu, pré-escuta e arrastar/soltar.
3. Aguardar passagem normal: o item que saiu de AGORA aparece como histórico cinza, apenas nome, sem duração nem estado. `ANTERIORES +25` continua acessível; T centraliza nos futuros.
4. Conferir as faixas alternadas por tipo: GRADE musical azul; MAPA comercial marrom. FIXO/PAUSA continuam respeitados.
5. Clicar PRÓXIMO manualmente enquanto música toca: o próximo deve começar no volume normal enquanto o áudio anterior faz fade-out de até 1,8 segundo. Não deve haver parada antes do próximo entrar.
6. Repetir com vinheta/comercial; durante o avanço automático, **não** pode haver fade-out nem fade-in.
7. Inserir TRILHA em loop; deixar tocar mais de um ciclo, pressionar PRÓXIMO e ouvir a saída com fade. Checar se não há travamento no contador do loop.
8. Repetir antes de PAUSA e antes de FIXO: o botão não pode atravessar o FIXO antecipadamente nem iniciar áudio após PAUSA automaticamente.
9. Testar marcadores de início útil/final útil e volume AR.
10. Caso ocorra problema no áudio real, encerrar o teste, preservar a R21F e enviar o log do Windows.

**Resultado local:** 45/45 testes do núcleo C++ no Linux Debug, 45/45 Release. A compilação da interface Qt 6 e a validação sonora no Windows não foram realizadas neste ambiente.
