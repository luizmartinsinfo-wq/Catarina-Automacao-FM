# Saída RDS para player de streaming

Quando uma música começa a tocar na programação principal, o Catarina Automação FM atualiza automaticamente:

`RDS/musica_atual.txt`

- A pasta **RDS** fica ao lado do executável. Se a instalação não permitir gravação nessa pasta, o programa usa a pasta RDS dentro dos seus dados de usuário.
- O TXT contém **ARTISTA - música**, com o artista em maiúsculas e o título em minúsculas, em uma linha UTF-8. Ex.: `ZEZÉ DI CAMARGO & LUCIANO - é o amor`.
- O arquivo é atualizado no início de cada música, inclusive a próxima música depois de uma vinheta ou comercial.
- Nos **intervalos comerciais**, o TXT passa a exibir uma mensagem definida em **Ajustes → RDS**, como o WhatsApp ou o slogan da rádio. O texto é editável e pode ser desativado; o padrão é `Catarina FM 87,9 - A rádio da nossa terra`.
- Vinhetas fora de intervalos comerciais, carimbos, trilhas, disparos rápidos e pré-escuta **não alteram** o conteúdo.
- O arquivo permanece com o último texto até a próxima mudança; reiniciar o programa não o apaga.
- No player de streaming, configure a leitura de metadados a partir desse caminho fixo. Esta integração gera o TXT; não configura automaticamente o player externo nem o sinal RDS do transmissor FM.

Este recurso não altera os decks, a programação, as transições ou a reprodução.
