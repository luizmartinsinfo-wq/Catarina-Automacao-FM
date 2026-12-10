# V0.17.0 — consulte primeiro `TESTES_V0170_WINDOWS.md` para a fila continua.

# V0.16.3 — Teste no Windows

28/28 testes de núcleo passaram em Release no Linux. Qt/áudio no Windows ainda não foram executados. Compilação Windows prevê 31 testes ao todo.

1. Extraia em pasta NOVA. Execute `COMPILAR_E_ABRIR_V0163.bat`.
2. Confirme que a grade original V0.16.1 existe no aplicativo novo e que o aplicativo original permaneceu intocado. Se não aparecer, pare e consulte o log; não apague nem sobrescreva a base antiga.
3. Com STOP, clique `ANALISAR TEMPOS`. Confira quais arquivos passam a ter duração e quais continuam `--:--` (sem metadados).
4. Clique com o botão direito numa música > Editar marcadores. Ajuste **INÍCIO ÚTIL**, **FINAL ÚTIL**, **MIX SAÍDA**, **MIX ENTRADA** e **FIM DA INTRO / LOCUÇÃO**. Salve e confira a tooltip da grade.
5. Marque o fim da intro em 30 segundos em uma música de teste. Dê PLAY no modo normal e confira o contador `FIM DA INTRO EM:` na parte de cima, sem que o player corte a música ou interfira no microfone. Confira que arrastar e soltar, GRADE e MAPA continuam funcionando.
6. Com a placa AR FISICAMENTE DESCONECTADA do transmissor, habilite `TRANSIÇÕES + MARCADORES NO PLAY (LAB)` e teste 3 músicas seguidas com marcações. Ajuste MIX entrada a 2s e MIX saída a 5s antes do final útil; escute se a transição entra e sai suavemente.
7. Confira Música→Vinheta Normal→Música e comercial MAPA (entra seco), PAUSA/FIXO, STOP e PRÓXIMO. Nenhuma ponte automática deve tocar.
8. Não editar a grade durante PLAY MIXADO nesta etapa: ainda há proteção antiga de revisão que pode parar o LAB. Testar edição futura apenas em modo normal.
9. Qualquer compilação com erro: enviar `COMPILACAO_WINDOWS_LOG.txt`. Qualquer áudio com corte/silêncio: relatar nome, trecho e mensagem do rodapé.

NÃO LIBERADO PARA AR.

Importante: o fim da introdução é somente contagem/aviso visual. O aplicativo **não faz a locução automaticamente** sobre a música nesta versão.
