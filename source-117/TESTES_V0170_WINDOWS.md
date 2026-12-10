# Roteiro de homologacao Windows — V0.17.0

Verifique em monitor isolado: 1) selecione saida AR da placa de teste; 2) desligue transmissor da placa; 3) confira GRADE/MAPA importados por copia; 4) marque transicoes PLAY; 5) toque musica-vinheta-musica, musica-musica com MIX de entrada/saida; 6) deixe atravessar 2 blocos comerciais e voltar a musica; 7) teste 15+ faixas sem pausa artificial a cada lote de seis; 8) arraste audio posterior ao trecho carregado, durante musica no ar; 9) tente arrastar proximo ja carregado: operacao deve ser recusada, mas audio nao para; 10) testar PAUSA, FIXO e dia seguinte em horario de laboratorio; 11) conferir intro de locucao e progressao; 12) avaliar clipping e audio silencioso com medidor externo.

Limites: a validação da placa de som/Qt6/FFmpeg no Windows continua pendente; nunca declarar apto ao AR com base apenas em testes de nucleo.
