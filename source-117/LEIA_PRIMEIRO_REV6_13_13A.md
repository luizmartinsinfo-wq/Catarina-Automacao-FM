# REV6.13.13A — correção da botoneira e pré-escuta

- Cores de fundo individuais dos cartões voltam a prevalecer, inclusive após a troca de tema. A antiga chave de cor global deixa de sobrescrever o cartão.
- Menu de pré-escuta alterna entre escutar e parar o mesmo áudio na playlist, cartões, biblioteca e botoneira. O STOP da botoneira permanece independente.
- Botão REFRÃO identificado no ícone: seleciona um arquivo e toca a partir do ponto manual previamente salvo, sem tocar primeiro o início. O menu de contexto oferece OUVIR REFRÃO. Para gravar/apagar o ponto, ouvir o arquivo, posicionar a barra da PRÉ e usar botão direito no comando REFRÃO. Não há detecção automática nem marcação IN/OUT nova.
- Pré-escuta usa somente a saída PRÉ e mantém o bloqueio de placa igual ao AR. Se o arquivo não tem ponto salvo, o aviso é no rodapé. TXT/leituras especiais continuam usando sua janela própria.
- Menos consultas repetidas e atualizações duplicadas da playlist. Não altera o salvamento oficial nem o motor de áudio.

## Validação
Sete testes do núcleo foram executados com sucesso. A compilação da interface Qt e os testes reais de áudio/seek, cores e menu de contexto precisam ser feitos no Windows, inicialmente fora do ar.

Compilar com GERAR_EXE_WINDOWS.bat.
