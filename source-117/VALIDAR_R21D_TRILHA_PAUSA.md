# R21D — TRILHA em loop e PAUSA dentro do MAPA

Base homologada: R21C. Esta atualizacao altera somente o loop das trilhas e o bloqueio indevido do drop de PAUSA nos comerciais.

## Instalar/testar
1. Extraia o ZIP inteiro numa NOVA pasta, sem misturar com a R21C.
2. Execute `COMPILAR_E_ABRIR_R21D.bat` no Windows 11 com o MSYS2/Qt 6 configurado.
3. Confira o titulo `R21D | TRILHA LOOP + PAUSA GRADE/MAPA`.
4. Coloque a saida AR fora da transmissao durante o teste inicial.

## Testar PAUSA no MAPA
1. Arraste a PAUSA da Biblioteca para entre COMERCIAL 1 e COMERCIAL 2.
2. Confirme que aparece entre eles, sem mudar o bloco para MUSICAL.
3. Coloque a PAUSA depois do ultimo comercial e depois antes do primeiro, usando o destaque horizontal.
4. Confirme que o item permanece salvo ao fechar e abrir o Catarina.
5. Deixe a grade tocar ate a PAUSA no bloco comercial: os decks anteriores devem encerrar e os proximos comerciais so devem iniciar apos CONTINUAR.
6. Teste mover a PAUSA dentro da grade, entre blocos e sobre bloco MAPA vazio.
7. Como antes, PAUSA nao pode ser inserida no item NO AR/historico ja executado.

## Testar loop
1. Com uma trilha cadastrada como TRILHA, arraste-a para um bloco da grade.
2. Confirme repeticao ate PRÓXIMO ou STOP.
3. Se a trilha tiver inicio/final util, verifique o trecho repetido.
4. Musicas, vinhetas e comerciais continuam sem loop por padrao.

Observacao: testes locais automatizados verificam a logica de janela da timeline; apenas um teste real no Windows verifica o audio e a interface Qt.
