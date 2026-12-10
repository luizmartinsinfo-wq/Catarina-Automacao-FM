# CATARINA AUTOMAÇÃO FM R21Z3 — USUÁRIOS E HORA CERTA VISÍVEIS

Esta versão incorpora o visual de tempo/lua da R21Z2 e corrige a ausência de interface para usuários e o comando da Hora Certa.

## Usuários
- Na primeira abertura, cadastre a senha do Administrador (mínimo 8 caracteres); não existe senha padrão.
- Faça login. O nome do usuário aparecerá na parte superior direita do Estúdio.
- Clique no usuário para `Trocar usuário` ou, como Administrador, `Gerenciar usuários e pastas`.
- Crie operadores, atribua permissão de PLAY/PAUSA/PRÓXIMO, STOP AR, pré-escuta e Botoneira; selecione quais pastas podem ver na Biblioteca.
- Operadores não podem abrir Ajustes nem editar GRADE/MAPA/Acervo/Marcadores ou configurações da Botoneira pelos comandos internos da interface; arquivos no Windows continuam sujeitos às permissões do sistema operacional.
- Na troca de sessão NÃO são acionados os players, a Timeline, STOP nem reload da Playlist. Se o novo login for cancelado, a tela permanece bloqueada, sem interromper o AR.
- Cadastro separado em `usuarios_operadores_v1.json` no diretório de dados local do Catarina; não altera o JSON da programação. O backup rápido já inclui esse JSON; o backup geral de migração dos MP3/WAV continua pendente.

## Hora Certa
- A Biblioteca exibirá a seção `HORA CERTA` com o comando `HORA CERTA` para arrastar para a GRADE musical, mesmo antes de cadastrar vozes.
- Para a locução funcionar, em `Ajustes > Biblioteca e Pastas > Cadastrar/Editar Pastas` cadastre pastas `Hora Certa (Carlos)` e `Hora Certa (Júlia)` com `Organização: HORA_CERTA` e códigos de pasta distintos, por exemplo `HC_CARLOS` e `HC_JULIA`.
- Dentro de cada pasta, grave `HORA_00.mp3` até `HORA_23.mp3`; `MIN_01.mp3` até `MIN_59.mp3`, e opcionalmente `MIN_00.mp3`. As frases `FR_MANHA_01.mp3` / `FR_TARDE_01.mp3` / `FR_NOITE_01.mp3` são opcionais.
- Arraste o comando `HORA CERTA` para sortear uma voz ou a pasta de um locutor para usar exclusivamente aquela voz. O relógio real é consultado no instante em que o comando entra no AR.
- Sem frases opcionais, toca apenas hora e minutos; não mistura locutores; se faltar HORA_XX ou MIN_YY necessário, não inventa áudio.

## Compilação e validação
1. Extraia o ZIP numa pasta nova, sem sobrescrever versões em operação.
2. Execute `GERAR_EXE_WINDOWS.bat` no Windows com MSYS2/Qt6 já instalado.
3. A saída AR deve estar isolada do transmissor durante os testes.
4. Compilação completa da interface Qt6 não disponível neste ambiente de geração; validar no Windows e, se necessário, enviar `COMPILACAO_WINDOWS_LOG.txt`.
