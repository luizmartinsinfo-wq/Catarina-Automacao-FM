# Catarina Automação FM 1.13.20-LAB-2M-R4P4

## Divisão de responsabilidades

**Catarina MAPA (aplicativo independente)**

- Monta a programação dos intervalos comerciais: horários, sequência e códigos.
- Produz os TXT comerciais da data ou do dia da semana.
- O Catarina Automação não cria, distribui ou edita esses blocos comerciais.

**Catarina Automação FM**

- Mantém os áudios e códigos comerciais C000–C999, incluindo grupos com diferentes arquivos ou leituras TXT e datas de validade por grupo e por item.
- Mantém a criação de áudios TTS, locuções e leituras TXT, assim como a GRADE musical.
- Lê o TXT enviado pelo Catarina MAPA, resolve os códigos cadastrados e executa o bloco no horário recebido.
- Permite as ações operacionais de execução na fila, sem regravar o TXT do Catarina MAPA.

## O que mudou

1. A área de códigos comerciais foi reunida a **Ajustes → Pastas e códigos → Comerciais C000–C999**.
2. Foi retirado o editor de distribuição de comerciais do Automação. Permanecem os códigos, o cadastro de arquivos e leituras TXT, as validades e o TTS.
3. A criação/edição de blocos de MAPA no painel da grade foi bloqueada. A edição de blocos musicais da GRADE continua disponível.
4. Com **Ler automaticamente o MAPA** ativado, antigos agendamentos comerciais são ignorados para evitar duplicação; seus cadastros continuam intactos, disponíveis apenas para pausa ou exclusão no histórico legado.
5. A leitura do MAPA passou a buscar, nesta ordem:
   - `DD-MM-AAAA.txt` da data consultada, por exemplo `02-11-2026.txt`;
   - arquivo do dia da semana, por exemplo `SEGUNDA.txt`;
   - `SEMANA.txt` somente de segunda a sexta;
   - `MAPA.txt` antigo como compatibilidade.

Se nenhum TXT for encontrado com a leitura MAPA ativada, a tela indica o erro. O programa **não gera um MAPA alternativo** com os agendamentos comerciais antigos.

### Como conectar os dois programas

1. No Catarina MAPA, configure uma pasta para exportar os TXT comerciais no formato de códigos e horários já aceito pelo Automação.
2. No Automação, entre em **Roteiros e grade → Programação por códigos (.TXT)**, marque **Ler automaticamente o MAPA preparado pelo Catarina MAPA** e escolha essa pasta.
3. Use **Validar MAPA recebido** para confirmar o arquivo encontrado e os códigos usados.
4. Cadastre os códigos, arquivos de áudio e TXT de leitura no Automação. O Catarina MAPA referencia esses códigos; não precisa recriar os áudios.

## Compatibilidade e testes

- A versão de origem **R4P3 foi preservada**, sem substituições.
- **Nenhum EXE foi gerado.** Esta entrega contém apenas código-fonte.
- Os 47 testes JavaScript existentes passaram com `node --test *.test.cjs`.
- Foram escritos testes Go para a ordem de leitura dos arquivos MAPA e para a desativação das inserções legadas. Não foi possível executá-los neste ambiente porque o compilador Go não está instalado.
- Antes de disponibilizar um executável Windows, ainda será necessário compilar e validar o fluxo completo com um TXT exportado pelo Catarina MAPA.
