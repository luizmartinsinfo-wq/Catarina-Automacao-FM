# Catarina Automação FM — R4P19 (biblioteca e botões compactos)

Repositório para compilar o executável Windows 11 do Catarina Automação FM.

## O que muda na R4P19

- Pastas abrem em modo Lista e a preferência é memorizada.
- Linhas de áudio com 23 px, nome em uma linha e duração opcional à direita.
- Pré-escuta/CUE na parte superior do navegador; pesquisa na parte inferior.
- Voltar, avançar, subir pasta, ir à raiz e duplo clique no vazio para subir.
- Pastas da raiz e atalhos laterais também ficam compactos no modo Lista.
- Botões de disparo com ícones apropriados, mini-ondas estilizadas e duração.
- Progresso real sobre a onda e barra inferior do início ao fim do áudio;
  a barra reinicia em cada repetição LOOP.
- Mantidas 1, 2 ou 3 colunas, cores próprias e edição de botões.

## Base preservada

O fluxo de compilação monta R4P13 e aplica sucessivamente os pacotes R4P14,
R4P15, R4P16, R4P17, R4P18 e, por último, `patches/r4p19-overrides.zip`.
A R4P19 altera apenas a interface, sem substituir as correções do motor de
áudio já aprovadas. As mini-ondas são visuais estilizados; a barra de tempo
utiliza a posição real do arquivo em reprodução.

## Gerar EXE pelo GitHub

1. Atualize este repositório mantendo as pastas `.github`, `patches` e `source`.
2. Abra **Actions → Catarina Automacao FM R4P19 - EXE Windows**.
3. Clique em **Run workflow** ou aguarde a compilação automática após o envio.
4. Quando todos os testes estiverem verdes, baixe o artefato
   `Catarina_Automacao_FM_R4P19_Windows`.

Teste o EXE fora do ar antes de substituir a R4P17 usada na rádio. Guarde o
executável R4P17 e as configurações existentes como reserva.