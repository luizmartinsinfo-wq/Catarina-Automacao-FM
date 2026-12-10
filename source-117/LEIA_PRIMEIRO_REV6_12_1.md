# REV6.12.1 — Cinco saídas e atualização de interface

Base: REV6.12 (Streaming / Acervo / Duração dos blocos).

## Áudio e Mixer
- Os IDs das três rotas anteriores são preservados: 0 AR, 1 Botões, 2 Pré-escuta.
- Novas rotas 3 e 4 (Saída 4 e Saída 5) para os cartões da botoneira, com dispositivo, volume e MUTE independentes.
- Renomeie qualquer uma das cinco saídas no campo acima de seus controles. O nome é salvo em QSettings e atualizado na seleção e na identificação do cartão. Não altera a função operacional da rota.
- As auxiliares começam sem dispositivo. É necessário selecioná-lo explicitamente. Se o dispositivo escolhido desaparecer, os botões daquela rota são interrompidos e ficam impedidos de iniciar até existir novamente um dispositivo válido. Não selecionar automaticamente outra saída.
- A configuração de placa, volume e MUTE das auxiliares é persistida; as regras e controles das três rotas anteriores não foram alterados. A GRADE/MAPA e o streaming continuam na rota AR; a pré-escuta da biblioteca continua na rota Pré-escuta. As auxiliares não são cópias simultâneas do AR.

## Atualização sem parar o áudio
- Botão ↻ no cabeçalho, acessível a operadores com permissão de reprodução. Chama a rotina de atualização de interface já existente: Biblioteca, ajustes de pastas, botoneira (redesenho) e visuais da playlist.
- Não fecha o EXE, não recria o player, não reinicia o motor de áudio. A rotina não é recuperação de travamento completo ou atualização de executável. Um reinício real sem interrupção exigirá um motor de áudio independente e comunicação entre processos.

## Validação
- Comparação com o ZIP original: alterações limitadas à interface (MainWindow e QuickBoard), novo cabeçalho de nomes, registro do cabeçalho no CMake e esta nota. Código do motor e testes C++ não alterados.
- Oito binários de regressão da REV6.12 foram reexecutados com sucesso (sem Qt/áudio real). Não representam testes da interface nova.
- Não há Qt 6.8 neste ambiente. Compilar no Windows com GERAR_EXE_WINDOWS.bat. Nenhum EXE foi produzido nesta entrega.
- Testar fora do AR: renomear as cinco rotas; cadastrar as auxiliares com dispositivos diferentes; encaminhar cartões para cada rota; volume/MUTE; fechar e reabrir para conferir nomes e auxiliares; desconectar uma auxiliar; atualizar a interface durante música, crossfade, Hora Certa e streaming. Confirmar ausência de falhas audíveis na placa oficial com monitor externo.
