# REV6.13.14 — Marcadores Pro (versão de teste)
Base: REV6.13.13A.
- Onda por canais L/R (mono replicado), régua temporal, zoom, marcadores existentes arrastáveis.
- Controles de pré-escuta no topo; seleção explícita de saída diferente do AR; interrupção se saída desaparecer.
- Início e fim do refrão com região colorida, audição delimitada, repetição no editor e armazenamento compatível com os pontos antigos em QSettings. A pré-escuta geral termina no ponto final (ou duração padrão configurável para marcações antigas).
- Arquivos originais e motor de AR não modificados. Marcadores de mixagem conservam os significados anteriores.
- NÃO implementados nesta revisão: detector automático de refrão, @REFRAO/TTS, exportação de carimbo de vinheta, teste de transição em duas faixas e integração de editor independente.
- Validar fora do ar em Windows/Qt 6.8+: seleção de placa, reprodução MP3, drag, zoom, saída/entrada e persistência, início/final/repetição do refrão, proteção contra saída removida, transições existentes. A precisão do fim do trecho depende dos eventos do player Qt.
- Compilar com GERAR_EXE_WINDOWS.bat. Não houve compilação Qt/Windows neste ambiente.
