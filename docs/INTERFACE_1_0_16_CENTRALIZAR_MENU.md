# 1.0.16 — ajustes de operação da interface

Estado: requisitos aprovados pelo operador para inclusão antes da compilação; implementação e testes pendentes. Complementa MOTOR_AUDIO_INDEPENDENTE.md. Não alterar motor, fila de execução, reconhecimento A/B, trilhas ou TTS.

## Centralização
- Adicionar botão compacto de tempo imediatamente após FUT. +1H, na mesma barra de AGORA (T), IR À HORA e ANT. +25; mesma altura e aparência. Mostrar duração atual de forma curta (30s, 1 min, 2 min, 3 min, 4 min, 5 min, 10 min, OFF).
- Clique esquerdo alterna 30s → 1 → 2 → 3 → 4 → 5 → 10 minutos → OFF → 30s. Sem menu adicional. Padrão inicial sugerido: 2 min; persistir escolha localmente em QSettings e restaurar ao abrir; não alterar configurações não relacionadas.
- A duração define o período de inatividade após navegação/edição manual antes de retomar acompanhamento automático do NO AR. Reiniciar contagem a cada nova interação relevante. Durante a suspensão, preservar posição, seleção e edição; nenhuma transição de áudio, atualização de snapshot, GRADE ou MAPA deve forçar rolagem. OFF desativa retorno automático, não os comandos manuais AGORA (T)/Centralizar no ar. AGORA (T) retorna imediatamente e retoma acompanhamento quando habilitado. Não confundir com intervalo de atualização da programação.
- Ao centralizar, posicionar o NO AR abaixo de até três itens históricos visíveis, sem contar cabeçalhos como itens. Histórico adicional continua acessível por navegação. Não destruir histórico nem modificar fila.
- Timer não bloqueante pertencente exclusivamente à GUI; nenhuma chamada de áudio, IPC mutante ou varredura de arquivos para ajustar visualização.

## Menu de contexto da GRADE
- Pré-escuta sempre em primeiro lugar; rótulo curto, ícone play verde mais destacado. Usar ação existente e preservar parada da pré-escuta.
- Inserir áudio: ícone arquivo/mais. Mover acima e Mover abaixo: setas distintas. Recortar, Copiar, Colar: ícones próprios se ações já existentes.
- Centralizar: alvo; Centralizar no ar: ícone distinto de rádio/NO AR. Preservar significado e comportamento dos comandos existentes.
- Excluir (item): X vermelho; manter Del se já aplicável. Esvaziar (bloco): lixeira laranja; preservar cabeçalho e semântica atual. Restaurar bloco (até 5 min): ícone desfazer; preservar janela de restauração existente.
- Editar marcadores na parte inferior, com ícone de ajustes.
- Separar grupos com linhas discretas; menu compacto, ícones legíveis em temas claro/escuro, sem depender só de cor. Usar ícones locais/Qt, sem downloads. Preservar todas as ações existentes, permissões, confirmação quando aplicável, proteção do NO AR/histórico e atalhos. Não adicionar operações de edição novas por inferência; não excluir ações não mencionadas sem aprovação.
- O menu abre sem processamento pesado; ícones reutilizados, sem leitura de rede ou recarga da playlist.

## Homologação adicional
- Testar ciclo completo e persistência após reiniciar GUI, inclusive OFF. Testar navegação, arrastar, edição, menu aberto, transições e publicação GRADE/MAPA durante suspensão. Verificar retorno após inatividade e retorno imediato via T; confirmar três itens históricos quando disponíveis.
- Conferir rótulos, ordem, ícones e contraste; testar cada ação, proteção de histórico/NO AR e restauração do bloco dentro da janela existente. Verificar que fechar/reabrir UI não interrompe áudio.
- Não considerar esta especificação como implementação concluída. Integrar à base reconstruída e executar testes da 1.0.16 antes da publicação do candidato.
