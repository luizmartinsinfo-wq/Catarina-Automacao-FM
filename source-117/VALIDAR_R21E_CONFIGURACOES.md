# CATARINA FM R21E — CENTRAL DE CONFIGURAÇÕES

## O que mudou
- Nova central de ajustes com navegação lateral e seções visuais.
- Mesmas funções de Mixer, Mixagem, Grade/MAPA, Estúdio, Marcadores e Diagnóstico.
- Biblioteca > Visibilidade das pastas: um controle Mostrar/Ocultar por pasta cadastrada.
- Ocultar não desvincula as pastas, não elimina os áudios e não altera itens já programados.
- Pasta padrão LEITURA/TXT também pode ser ocultada na Biblioteca visual.
- Preferências de visibilidade continuam salvas na chave `biblioteca/ocultas` (IDs originais).
- Dados e preferências da R21D são copiados para o espaço independente R21E somente quando ainda não existem.
- A R21D, o motor de áudio, a playlist e a lógica de sorteio não foram alterados.

## Como testar no Windows
1. Extraia a versão R21E em uma pasta nova.
2. Execute `COMPILAR_E_ABRIR_R21E.bat` (MSYS2 + Qt 6 instalados).
3. Confira no título: `R21E | CENTRAL DE CONFIGURAÇÕES + VISIBILIDADE`.
4. Abra `Ferramentas / Ajustes`, navegue pelas seções à esquerda.
5. Em `Biblioteca e Pastas`, oculte uma pasta visível. Confira que desaparece do painel da Biblioteca.
6. Volte aos ajustes e escolha `MOSTRAR`: a pasta deve reaparecer sem recadastrar ou reescanear.
7. Abra uma grade que já utilize um áudio dessa pasta. Confirme que ele continua na programação.
8. Feche o programa e abra de novo. Confirme que a visibilidade foi preservada.
9. Confira a pré-escuta, a mixagem e os botões do estúdio. Faça testes com a saída AR fora do transmissor.

## Limites do teste
- Interface Qt 6 e execução em Windows precisam ser verificadas no equipamento da rádio.
- Backup geral centralizado e instalador em `C:\Catarina Automação FM` ainda NÃO fazem parte desta versão.
- Não copiar o HD de músicas para o backup; módulo será implementado depois.
