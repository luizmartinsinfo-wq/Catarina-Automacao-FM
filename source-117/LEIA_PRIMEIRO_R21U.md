# Catarina Automação FM — R21U | Refinamentos visuais

## Inclusões da versão

- Somente a engrenagem no topo; Mixer em **Configurações > Áudio e Mixer** e bloqueio em **Configurações > Estúdio > Travar/Liberar Painéis**.
- TXT removido da barra visual de ícones; acesso em **Configurações > Playlist e Mapa > Leitura / Mini Playlist** e no painel **Leitura**.
- Marca (imagem da rádio ou texto substituto) e nome do software centralizados no mesmo eixo.
- Ícones da barra sem o efeito de elipses/linhas residuais; iluminação somente no contorno ao passar o mouse, configurável em Ajustes.
- Controles acima da Playlist compactos e com dicas completas ao passar o mouse.
- Tempos da Playlist completos: removido o sufixo `ÚTIL` da célula, mantida a informação na dica, largura corrigida; fontes da grade levemente reduzidas.
- Dados/preferências importados primeiro da R21T, preservando a instalação anterior.

## Como compilar e testar (Windows)

1. Extraia o ZIP numa pasta nova.
2. Execute `COMPILAR_E_ABRIR_R21U.bat` (MSYS2/Qt6 já instalado).
3. Com o AR isolado da transmissão, confirme: top só engrenagem; dentro dos Ajustes há Mixer, travar painéis e Leitura/TXT; logo e nome alinhados; barra sem formas fantasmas; cabeçalho da Playlist legível; coluna TEMPO com `≈ 02:35` completo inclusive ao estreitar o painel.
4. Confira centralização automática, Delete protegido, PAUSA, Playlist, botoneira e Leitura.

**Validação:** núcleo C++ pode ser testado localmente; compilação e apresentação da interface Qt 6 devem ser verificadas no Windows. Esta atualização não altera o motor AR, a Timeline nem os algoritmos de mixagem.
