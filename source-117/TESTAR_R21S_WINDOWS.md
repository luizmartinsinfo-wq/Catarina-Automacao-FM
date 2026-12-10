# Validação R21S no Windows

## Checagens de compilação
- Execute somente `COMPILAR_E_ABRIR_R21S.bat` em uma pasta nova.
- Se Qt 6 falhar: não use a versão para transmissão, envie o log integral.

## Barra do estúdio
- Ao iniciar, ícones PLAY, PAUSE, NEXT, STOP, VOLUME, UP, DOWN, +AUDIO, +PAUSA, TXT, CENTRALIZAR, EXCLUIR presentes.
- Confirmar proteção do STOP, Delete somente para futuro e T centralizar.
- Arrastar um ícone sobre outro, trocar estilo, ativar nomes, redimensionar e restaurar padrão.
- Janela estreita: a barra deve rolar horizontalmente sem aumentar a largura mínima do painel Playlist.

## Atalhos da botoneira
- Em ABA 1 cadastrar botão e atribuir F1. Em ABA 2 acionar F1; volta para o mesmo botão da ABA 1.
- Bloquear F1 duplicado em ABA 2 e bloquear T e Delete.
- Usar Ctrl+1 em outro botão; reiniciar Catarina e confirmar persistência.
- Parar botão manualmente: não disparar cadeia configurada como 'Ao terminar'.
- Remover atalho e remover botão: não executar com tecla antiga.
- Testar saídas individualmente e com AR fisicamente desconectado da transmissão.

## Retorno
- Se falhar: preservar R21R e enviar `COMPILACAO_WINDOWS_LOG.txt` ou captura com descrição da ação.
