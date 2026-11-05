# Catarina Automação FM — R4P6: logo da estação no Estúdio

Esta versão é uma cópia independente da R4P5. O código-fonte anterior, os
cadastros e as mídias existentes não são alterados.

## Como usar

1. Abra **Ajustes → Aparência**.
2. Na caixa **Logo no cabeçalho do Estúdio**, escolha uma imagem em **PNG**,
   preferencialmente com fundo transparente e resolução de até 2048 × 2048,
   com tamanho máximo de 2 MB.
3. Confira a prévia e clique em **Salvar logo**.
4. Volte ao **Estúdio**: a imagem aparece à esquerda de
   **Central de operação / Estúdio**. A engrenagem e os VUs não mudam.
5. Para trocar, escolha outro PNG e salve. Para apagar, use **Remover logo**
   exclusivamente em **Ajustes → Aparência**.

Não há botões, links, atalhos, ícones de edição ou controles dentro ou sobre a
logo do Estúdio. Quando não há imagem cadastrada, o cabeçalho fica como antes.

A imagem é persistida como `logo-estudio.png` **na pasta de dados já existente**
do perfil do aplicativo. Não são criadas novas pastas, códigos de áudio ou
cadastros, e nenhum arquivo de música, comercial ou grade é reescrito.

## Segurança e verificação

- A importação aceita apenas PNG real, validado pelo decodificador, com limite
  de tamanho e resolução e gravação por arquivo temporário/renomeação.
- Salvar e remover exigem a sessão operadora ativa. A consulta não altera nada.
- Há testes Go de validação, persistência e exclusão e testes JavaScript para
  garantir que os controles permaneçam exclusivamente nos ajustes.
- O arquivo ZIP com o código continua independente dos pacotes anteriores.
- **EXE**: o EXE Windows de navegador pode ser gerado com Go >= 1.24;
  o pacote completo da janela Qt depende da compilação Windows com Qt.

## Compilação entregue

O EXE R4P6 para Windows 64 bits foi compilado com Go 1.24.10, como aplicativo
de navegador. A compilação não inclui a janela Qt; essa janela exige o build
específico do Windows e não deve ser substituída pelo EXE de navegador em
uma operação que dependa de áudio contínuo com o Chrome fechado.

Foram aprovados `go test ./...`, `go vet ./...` e as 49 suítes de testes JS.
Foi corrigida a expectativa de um teste legado de MAPA, que ainda exigia
`MAPA.txt` apesar de a R4P4 ter introduzido os arquivos de dia da semana.
