# Catarina Automação FM — REV6.12

Base: REV6.11 B4. Código-fonte para compilação local no Windows; não contém EXE novo.

## Novidades
- Biblioteca em três grupos: COMANDOS (inclui trilhas), GERAL e MÚSICAS. Categorias técnicas, códigos, pastas, regras de mixagem e MAPA preservados.
- Duração nominal total à direita do cabeçalho de cada bloco GRADE/MAPA. O sinal `+` indica total parcial (pausas, loops, leituras, duração desconhecida). Não desconta sobreposições de mixagem.
- Ajustes > Streaming e retransmissão: nome, URL direta HTTP/HTTPS e duração em minutos; teste de conexão silencioso com player separado. O nome inicial é A Voz do Brasil; a URL precisa ser informada, não há endereço oficial embutido.
- Arraste STREAMING (COMANDOS) para a GRADE/MAPA e salve os dados. Para entrada pontual, coloque como primeiro item de bloco FIXO, com a automação em execução. Nesse caso o término é calculado pelo horário nominal mais a duração. Em bloco normal a duração começa na entrada real. Não há pré-conexão automática antes do horário.
- Fim da duração, PRÓXIMO e STOP funcionam como limites da retransmissão. Uma tentativa de reconexão (limite de 15 s por tentativa) e avanço para o próximo item se não recuperar. Durante streaming, use PRÓXIMO ou STOP em vez de PAUSAR.
- Os itens têm duração e URL persistidas. Sintaxe TXT: `[STREAM:3600|A Voz do Brasil|https://endereco-direto-do-audio]` (exemplo ilustrativo, substitua pela URL real). Use somente URL pública sem credenciais. Compatibilidade com formatos depende do backend multimídia Qt/Windows.

## Testes
Teste específico streaming_rev612 e sete testes de regressão C++ compilados e executados com GUI desativada. A interface Qt/Windows, áudio real, estabilidade de rede e horários fixos ainda requerem teste local. Não colocar diretamente no AR sem verificar a saída, entrada, término, falha de conexão e retorno à programação. Preserve os JSON/TXT e faça backup antes de atualizar.

Compile pelo GERAR_EXE_WINDOWS.bat.
