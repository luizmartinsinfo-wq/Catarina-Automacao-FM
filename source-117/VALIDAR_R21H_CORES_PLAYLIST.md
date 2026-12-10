# Catarina Automação FM R21H — validação no Windows (Qt 6)

Base preservada: R21G. Alterações desta etapa: **somente aparência da Playlist/Grade e editor visual de cores**. Não altera o motor de áudio, as transições, a programação, a Biblioteca ou o sistema de FIXOS.

## Compilar e abrir

1. Extraia o ZIP em uma pasta **nova**, separada da R21G.
2. Execute `COMPILAR_E_ABRIR_R21H.bat`. O programa usa o Qt 6/MSYS2 já instalado, sem downloads automáticos.
3. Confira o título: `R21H | GRADE PERSONALIZÁVEL`.
4. Teste inicialmente sem conectar a saída AR à transmissão.

## Verificações do layout

1. Os cartões `AGORA` (laranja) e `PRÓXIMO` (verde) devem ter uma **única cor sólida de fundo**, inclusive atrás do nome, do tempo e da identificação. A barra de progresso usa uma linha discreta, sem tarja preta.
2. Em `Ferramentas / Ajustes > Aparência da Playlist`, confira a **prévia** e os controles de cores. Em `Estúdio e Visual`, o atalho `PERSONALIZAR CORES DA PLAYLIST` leva à mesma tela.
3. Edite `Fundo do AGORA` e `Letras do AGORA`: os dois devem mudar imediatamente, sem mudar `PRÓXIMO`.
4. Edite `Fundo do PRÓXIMO` e `Letras do PRÓXIMO`: também independentes.
5. Edite a cor `GRADE — linha A` e `GRADE — linha B`; confira a alternância nas músicas. Faça o mesmo com `MAPA — linha A` e `MAPA — linha B`.
6. Confira os ajustes independentes de títulos, histórico, FIXOS, fundo e seleção de linha.
7. Feche e abra o programa: as cores escolhidas devem continuar gravadas.
8. Clique em `RESTAURAR CORES ORIGINAIS DA PLAYLIST`, confirme e verifique o retorno às cores padrão. A opção altera **somente aparência**.

## Regressões a conferir

- Os cartões `AGORA` e `PRÓXIMO` não devem repetir os áudios na lista.
- O histórico anterior continua discreto, apenas com nome.
- Playlist, MAPA, PAUSA, pré-escuta, marcadores, mixagem e arrastar devem preservar o comportamento da R21G.
- O PRÓXIMO manual com transição continua usando o mecanismo da R21G (sem alteração nesta versão).
- A R21G e seus dados originais não são sobrescritos: a R21H copia os dados necessários para uma pasta de aplicativo independente.

## Limitação da validação local

O ambiente em que este ZIP foi preparado não tem Qt 6 Widgets/Multimedia instalado. Os testes do **núcleo C++** foram executados localmente, mas a compilação gráfica e a conferência das cores no Windows dependem deste teste.
