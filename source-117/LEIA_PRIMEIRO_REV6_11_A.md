# REV6.11 A — primeira etapa meteorológica
Base REV6.10. Fonte existente MET Norway, com aceite e cache originais.
- Largura do cartão: 160–320 px nas configurações Estúdio/Visual (opções meteorológicas).
- Variáveis de prompt: TEMPERATURA, TEMPO_ATUAL, UMIDADE, VENTO, FONTE_TEMPO, HORARIO_PREVISAO. Dados de previsão, não medição local. Sem dados válidos, não inventar.
- Dados em memória; não consulta a rede a cada geração. Não altera ganho, compressor, trilhas ou motor de reprodução.
- Não inclui ainda Meteored (credenciais e formato contratado necessários), sensação térmica, previsão diária, chuva, notícias, drops, últimas músicas ou janela detalhada.
- Testar com saída isolada: aceitar termos MET e ativar consulta online; conferir cartão; produzir texto com variáveis; inserir comando na grade e gerar; desligar consulta e testar novo comando.
- Qt6 Windows não compilado neste ambiente.
