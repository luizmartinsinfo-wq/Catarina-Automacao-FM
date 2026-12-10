# CATARINA AUTOMAÇÃO FM R21Z18C — TOPO COMPACTO E VU DE ÁUDIO REAL

Base integral: R21Z18B. Esta entrega contém TODO o código-fonte. NÃO há EXE.

## Novidades
- Topo com altura configurável de 84 a 138 pixels.
- Logo maior (265 px de largura padrão, ajustável de 175 a 320), proporção preservada.
- Dois VUs estéreo entre marca e EM EXECUÇÃO: modelos LED Broadcast, Digital Moderno, Analógico Clássico.
- VUs recebem buffers PCM de QMediaPlayer dos canais AR, dos decks de mix, Hora Certa e trilhas BG; jamais da PRÉ-ESCUTA e dos botões.
- Os três desenhos usam o mesmo sinal RMS e pico (picos com hold, ataque e queda). Nenhuma animação artificial.
- Exige Qt 6.8 ou superior para QAudioBufferOutput. O CMake bloqueia compilacao com Qt antigo em vez de gerar VU ficticio.
- **Limitação técnica**: Qt fornece PCM decodificado antes do volume dos devices. O software aplica os volumes/mute dos QAudioOutput e agrega as energias dos players em reprodução. Isso reflete os players do AR, mas **não é uma medição sample-exata do mix de hardware**. Latência de buffer e volume externo da placa não são captados.
- Engrenagem deslocada para a direita, junto do perfil Admin, mais compacto.
- Data/relógio e cartões com espaços reduzidos.
- Barra de comandos e atalhos da playlist compactados; altura dos comandos ajustável.
- Layout se adapta a janelas estreitas preservando o acesso aos comandos: reduz marca e VU visualmente e pode ocultar o clima em larguras muito pequenas, sem alterar as preferências salvas.

## Onde ajustar
Ajustes → Estúdio → **TOPO COMPACTO E VU ESTÉREO**: altura do topo, largura da logo, largura do VU, altura dos comandos, mostrar/ocultar, modelo.

## Segurança / validação
Nada altera o estado NO AR, a playlist, os dados salvos, os marcadores, o backup ou o gerenciamento de dispositivos. Os VUs somente observam buffers decodificados dos players do AR.
Exige compilação e teste Qt6/Windows local; especialmente validar as leituras durante crossfade, Hora Certa e BG em operação com a transmissão isolada. Antes de substituir uma versão estável, testar com saída AR desconectada do transmissor.
