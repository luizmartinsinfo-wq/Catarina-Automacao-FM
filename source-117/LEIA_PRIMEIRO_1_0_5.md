# Catarina 1.0.5 — manutenção

Base: candidato 1.0.5 derivado da versão 1.0.4, preservando suas otimizações, o motor AR e os arquivos originais.

## Acervo
- Célula de referência de 90 px, ícone de 30 px, fonte de 10 px, margem interna de 1 px e nenhum espaço adicional entre as células ou categorias.
- Altura mínima de 44 px; altura aumenta apenas conforme o título mais longo de cada categoria. QTextLayout mede e desenha o título completo, com quebra de linha, sem reticências. Identificadores sem espaço podem quebrar entre caracteres. Listas de arquivos e pesquisa mantêm os títulos integrais do candidato anterior.
- Verificar no Windows em diferentes DPI, tamanhos de fonte e largura do Acervo. Outras áreas da automação não foram redesenhadas.

## Previsão FIXO
- Previsão observacional recebe data civil, minuto e tipo de FIXO. Rígido reinicia previsão no horário programado; flexível considera o fim estimado do áudio ativo e a tolerância configurada. Entradas anteriores que não cabem são indicadas como previstas para descarte; não são apagadas da grade nem enviadas ao AR por este cálculo.
- Respeita registro de FIXOS executados, pausa manual, configuração de pausa programada e precedência do rígido quando coincide com flexível. O motor de reprodução e o código real de disparo não foram modificados.
- Teste novo verifica cenário domingo 23:30 -> segunda 05:00 FIXO -> BOM DIA 87 08:00, dentre 25 verificações. Pontualidade depende também das durações e mix reais; não garante 08:00 em uma grade efetivamente atrasada após o FIXO.

## Meteored
- Mantém última previsão em memória em caso de falha temporária; mostra DESATUALIZADO quando não há previsão válida. Dados antigos não entram no TTS. A última leitura sem validade do provedor é limitada a seis horas da consulta.
- Consulta cache a cada minuto sem realizar chamada de rede a cada minuto. Seleciona a hora atual da resposta já recebida quando disponível. Separa vencimento/intervalo diário do horário. Continua respeitando intervalo mínimo configurado, validade e HTTP 429.
- Registra mudanças de estado no log de ocorrências sob METEORED e mostra diagnóstico no tooltip (sem chave). Chave e termos continuam obrigatórios. A previsão é modelada, não medição de estação.
- Não foi possível consultar a API da conta do operador ou compilar/testar Qt no ambiente Linux. Não há confirmação da causa remota específica do desaparecimento da temperatura. Nenhum cache meteorológico persistente foi criado; em nova sessão é necessária uma consulta válida.

## Validação
Oito testes de regressão do núcleo executados em Linux (Debug, GUI desligada), 8 aprovados. Interface Qt/Windows, API autenticada, densidade visual, estabilidade e áudio ao vivo ainda precisam ser homologados. Sem instalador nesta etapa.
