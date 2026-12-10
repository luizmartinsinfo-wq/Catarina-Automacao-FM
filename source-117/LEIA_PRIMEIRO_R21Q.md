# CATARINA AUTOMAÇÃO FM — R21Q (código-fonte completo)

Base: R21P. Esta entrega contém o projeto inteiro, compilação automática local com MSYS2/Qt6 e testes. **Não é um EXE pré-compilado.**

## Instalação / compilação no Windows 11

1. Extraia o ZIP para uma pasta nova. **Mantenha a R21P intacta** para eventual retorno.
2. Abra `CATARINA_R21Q_COMPLETA`.
3. Clique duas vezes em **`COMPILAR_E_ABRIR_R21Q.bat`**.
4. Aguarde o resultado da compilação local e verifique o EXE `dist/CatarinaFM_R21Q_CONTADORES_PAUSA_BLOCO.exe`.
5. Se falhar, envie o `COMPILACAO_WINDOWS_LOG.txt` completo, sem substituir o programa em uso.

## NOVA BOTONEIRA — PRINCIPAIS FUNÇÕES

- 3 abas independentes. Inicialmente sem botões; cadastros antigos não são exibidos, e seus arquivos originais NÃO são removidos.
- Nome da aba editável com o botão ✎ ou duplo clique no nome. Cada aba tem 1 ou 2 colunas independentes e rolagem.
- Arrastar áudios da Biblioteca ou do Explorador para a área vazia cria cartão. Arrastar sobre um cartão pede confirmação antes de substituir. Arrastar um cartão sobre outro reordena (na mesma aba).
- Clique toca o áudio; novo clique no botão em execução o interrompe. PARAR BOTÕES para os disparos das 3 abas sem STOP AR.
- Onda real obtida silenciosamente por QAudioDecoder, sem reproduzir o arquivo. Em formatos que não possam ser decodificados, o botão continua tocável, sem inventar uma onda.
- Progresso da reprodução preenche toda a superfície do cartão (da esquerda para a direita), sem interromper o áudio.
- Botão direito: editar nome, ícone, cor, saída individual (AR / BOTÕES / PRÉ), ação ao terminar, arquivo, marcadores; pré-escutar, parar e excluir cartão sem excluir MP3.
- Sequência ao fim: parar, acionar a GRADE, abaixo, acima, esquerda, direita ou loop. Posições inexistentes não disparam nada; a escolha é relativa à coluna configurada na aba.
- Configuração da botoneira é guardada separadamente em `botoneira_r21q`. Sem migração automática dos 12 cartões antigos.

## AJUSTES NO ESTÚDIO E LEITURA

- PAUSA da GRADE identificada sem repetir três vezes a palavra.
- Destaque piscante puramente visual nas linhas de PAUSA (âmbar), TRILHA (ciano), TXT/LEITURA (lilás) e nos cartões operacionais correspondentes.
- Cartão PRÓXIMA PAUSA exibe uma contagem calculada quando as durações são conhecidas, ou `CALCULANDO` / `SEM TEMPO` / `SEM PAUSA` quando não é possível estimar. Não inventa segundos.
- Comandos da grade mais compactos. A centralização automática e os 6 itens históricos não foram alterados.
- Mini Playlist de Leitura mantém vinheta de entrada, trilha em loop, leitura, vinheta de saída e retorno automático à GRADE **depois de o operador acionar LIDO/ENCERRAR e de terminar a vinheta**. Volume padrão da trilha de leitura 100%; ajuste manual salvo a partir desta versão.

### Escopo de segurança

O motor principal da GRADE/MAPA, transições MIX e o código de programação não foram reescritos nesta versão. As transições internas por marcadores na Mini Playlist **não foram integradas ao motor nesta versão**: permanecem os acionamentos atuais das vinhetas e da trilha, para não arriscar interrupções do AR.

### Validação

48 testes automatizados do núcleo C++ (inclui 17 cenários novos de navegação da botoneira) passaram em ambiente Linux sem interface Qt. **A interface Qt6, áudio nas três placas e o comportamento das transições ainda precisam ser compilados e testados no Windows antes de usar no ar.** Comece com saída AR isolada do transmissor.
