# A implementar depois da estabilidade da playlist V2

Pedido do operador (12/11/2026): preservar os botões atuais e permitir **saída de áudio individual por botão**, além das saídas atuais independentes do AR e da pré-escuta. Uma tecla pode usar pré-escuta; outra pode escolher outra placa/dispositivo físico; mudanças nunca devem interromper o áudio principal.

Também implementar **hot-plug de dispositivos** com detecção de chegada/remoção e atualização imediata da lista sem reiniciar o Catarina. A identidade do dispositivo deve ser baseada no identificador persistente do endpoint e não na posição da lista; quando um endpoint desaparece, silenciar somente a rota afetada, sinalizar falha e oferecer substituição segura, **sem transferir automaticamente para o AR**. Se o dispositivo reaparece, recuperar apenas conforme política autorizada. Testar troca de USB, reordenação de dispositivo padrão, Bluetooth, desconexão da interface, fallback controlado e persistência por botão.

**NÃO executar nesta entrega**: prioridade exclusiva na grade, no cursor real e na ETA até a verificação no Windows. Não alterar drivers/saídas, botões e XAML durante integração V2 da playlist.