# Catarina Automação FM 1.0.2 — homologação

Base: 1.0.1, correções de tempo dos ausentes e layout/histórico incorporadas.

- Cabeçalhos dos três painéis ocultos no modo normal, disponíveis no modo de reorganização. Três itens anteriores no modo centralizado; ANT. +25 preservado.
- Durações: ausência sinalizada soma zero. Sondagem silenciosa dos próximos arquivos, inclusive depois de pausas, antes de iniciar AR, até oito caminhos por lote; sem teste de existência síncrono na fila automática; novas tentativas após 120 segundos. Duração medida em cache da sessão, previsão provisória marcada com ≈. A leitura pode demorar dependendo do arquivo/codec/rede. Cabeçalho apresenta total conhecido (parcial enquanto houver tempos desconhecidos).
- Códigos compartilhados para áudios de nomes diferentes; seleção múltipla no cadastro por Ctrl/Shift; mesmo código cria subgrupo de sorteio. Sorteio fixado por ocorrência, sem repetir a última escolha daquele código enquanto houver alternativas no mesmo processamento. Reabertura preserva escolhas anteriores. Código da pasta continua sorteando toda a pasta. IDs e nomes físicos preservados. C000–C999 continuam reservados aos comerciais e ao rodízio existente. Códigos de pasta/ comandos reservados não devem ser usados como códigos individuais.
- Códigos individuais de um dígito ou alfanuméricos iniciados por número. Cada banco Hora Certa usa código válido de pasta cadastrado na categoria HORA_CERTA (até 10 caracteres, respeitando reservas do sistema).
- Hora Certa: H00–H23 e M00–M59, maiúsculas/minúsculas, aceitos com HORA_00–HORA_23 e MIN_00–MIN_59. Se coexistirem, prioridade ao nome longo. MIN_00/M00 é opcional. Não misturar bancos de voz.
- Nenhuma alteração no motor de mixagem/ganho FORÇA REAL. Nenhum áudio original renomeado.

Validação local: núcleo C++ em Linux, sem Qt; 148 verificações novas, 216 verificações de ausência, arquivos reais DOM.txt/Mapa.txt (65/53 blocos). Compilação GUI/Windows e teste real de duração dos MP3, seleção múltipla e execução de Hora Certa ainda necessários. Testar fora do AR, fazer backup antes de atualizar. Catálogo com códigos compartilhados pode ser incompatível com a versão 1.0.1: preservar backup anterior para eventual retorno.
