# Catarina Automação FM 1.13.20 — LAB 2K: GRADE por data ou dia da semana

## Como funciona

A pasta `GRADE` aceita dois tipos de arquivo TXT, com **o mesmo conteúdo e a
mesma sintaxe de horários e códigos de sempre**:

1. **Data específica:** `DD-MM-AAAA.txt`, por exemplo `01-11-2026.txt`,
   `02-11-2026.txt` ou `25-12-2026.txt`.
2. **Grade semanal padrão:** `DOMINGO.txt`, `SEGUNDA.txt`, `TERCA.txt`,
   `QUARTA.txt`, `QUINTA.txt`, `SEXTA.txt` e `SABADO.txt`.

Para cada dia consultado, o Catarina procura **primeiro o TXT da data exata**.
Se não houver, usa o TXT daquele dia da semana. Os dois arquivos **não são
somados**: a data específica substitui a grade semanal somente naquele dia.

Exemplo em novembro de 2026:

| Dia | Arquivo lido |
| --- | --- |
| Domingo, 01/11 | `01-11-2026.txt`, se existir; senão `DOMINGO.txt` |
| Segunda, 02/11 | `02-11-2026.txt`, se existir; senão `SEGUNDA.txt` |
| Terça, 03/11 | `03-11-2026.txt`, se existir; senão `TERCA.txt` |

Para o comportamento automático de troca de dias, configure o caminho da
**pasta GRADE**, não o caminho de um TXT individual. O formato de data é
sempre `DD-MM-AAAA`, com zeros à esquerda e data válida.

## Locais atualizados

- Leitura da GRADE no modo automático e consulta antecipada dos próximos dias.
- Editor de blocos TXT: modifica o arquivo realmente escolhido para o dia.
- Monitoramento de GRADE de hoje e amanhã, identificando entrada/remoção de
  arquivo por data e reavaliando somente os blocos ainda não tocados.
- Localização automática de pastas GRADE que tenham apenas arquivos por data.

`MAPA/MAPA.txt` mantém o funcionamento existente, sem mudança. Áudios no ar
e blocos manuais permanecem protegidos das substituições automáticas.

## Entrega

- Base: cópia separada do LAB 2J; versões anteriores mantidas intactas.
- Esta etapa entrega **somente o código-fonte e os testes**. Nenhum EXE foi
  gerado; a compilação para Windows depende de autorização posterior.
- Diretórios de dados de laboratório LAB2I continuam com os mesmos nomes
  para preservar os testes existentes (não são dados de produção).
