# Catarina Automação FM — R21Z17 — PRÉ-ESCUTA DAS LOCUÇÕES NA GRADE

## Origem e estabilidade
- Base: R21Z16 completa; R21Z15 sincronização TXT/Playlist, programa semanal, BG dinâmico, Hora Certa, e A/B preservados.
- A R21Z16 anterior não é modificada pelo ZIP. O projeto abre com perfil R21Z17 e copia preferências da R21Z16 sem sobrescrever configurações existentes.
- **Este pacote contém somente código-fonte, testes e scripts de compilação. Não contém EXE.**

## Correção de pré-escuta
- Selecionar uma linha de áudio na GRADE e dar 2 cliques ou botão direito → Pré-escutar.
- A GRADE agora usa o mesmo player e a mesma validação de placa de PRÉ-ESCUTA da Biblioteca, sem enviar sinal para a placa AR.
- Áudios AUTOLOC (`22111500A.mp3`, `22111500B.mp3`) são reproduzidos pelo caminho físico salvo na ocorrência da GRADE, independentemente de cadastro de programa.
- Quando houver programa com pasta de BG válida, a pré-escuta toca introdução + voz + BG com ducking + encerramento, tudo na placa PRÉ (player/saída de BG independentes do motor AR).
- Sem BG ou sem programa registrado, reproduz a locução seca.
- Stop da PRÉ interrompe voz, BG e temporizadores; também limpa título/contador. Troca da placa PRÉ cancela prévia em execução.
- Se a saída PRÉ estiver igual à AR ou sem dispositivo, a pré-escuta é bloqueada e mostra a causa. MUTE/volume zero e arquivo ausente também recebem aviso; falhas do decodificador são mostradas.
- A versão não modifica a execução NO AR, a GRADE ou os cadastros do Acervo.

## Teste no Windows
1. Extraia o ZIP em pasta nova, sem sobrescrever R21Z16.
2. Execute `GERAR_EXE_WINDOWS.bat` em Windows com MSYS2/Qt6 já instalado, para compilar localmente **somente quando autorizado pelo operador**.
3. No mixer, selecione uma **placa física diferente** para PRÉ-ESCUTA e AR; confira volume e MUTE.
4. Com AR isolado, selecione uma locução automática A/B na GRADE. Pré-escute por 2 cliques e pelo menu contextual. Teste com e sem programa/BG.
5. Clique em STOP PRÉ durante introdução, voz e encerramento. Garanta que AR não para e não há BG residual.
6. Teste também música, vinheta, LEITURA TXT e prévia da Biblioteca. Preserve comprovantes e histórico.

## Verificações disponíveis
- Testes automatizados do motor (CMake/CTest) podem ser executados separadamente. O teste visual/Qt6/driver de áudio necessita Windows, não foi possível executá-lo neste ambiente.
