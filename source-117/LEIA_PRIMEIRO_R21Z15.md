# CATARINA AUTOMAÇÃO FM — R21Z15 | TXT diário sem bloqueio

Esta entrega parte EXCLUSIVAMENTE da R21Z14 completa fornecida pelo operador,
preservando as funções de desfazer o bloco da GRADE/MAPA por 5 minutos.

## Falha reproduzida com o TXT do dia 22/11/2026

No bloco 12:25, o TXT exige 11 itens e duas ocorrências da vinheta
`CA_TA_RI_NA_FM` (posições 1 e 5). A Playlist antiga tinha 10 itens.
A R21Z14 recusava o bloco quando a resolução de uma segunda ocorrência
pendente tentava consumir a única ocorrência antiga e não encontrava outra.
Mesmo a troca válida para `MARÍLIA MENDONÇA - supera (ao vivo)` não entrava.

## Alterações

- Uma vinheta reconhecida por nome único no PRÓPRIO bloco pode ser
  reutilizada em tantas posições distintas quanto o TXT determinar.
  Cada ocorrência recebe um ID de slot diferente.
- Os nomes que não puderem ser identificados com segurança são mostrados
  como ITEM PENDENTE — NÃO EXECUTAR; não bloqueiam o restante do bloco,
  não tocam e valem 0 segundo na previsão. Não escolher áudio aleatório.
- A opção RESTAURAR BLOCO FUTURO PELO TXT usa exatamente a mesma regra;
  mostra quantos nomes ainda estão pendentes antes de confirmar, realiza
  backup e preserva o NO AR e o histórico.
- O baseline de origem passa a acompanhar a NOVA sequência (incluindo
  inserções antes da primeira música), impedindo uma próxima releitura
  de interpretar tudo como edição manual e gerar duplicações.
- Aviso de sincronização agora identifica bloco/ID causador de recusa,
  sempre que puder diagnosticar a causa, e grava a mesma prova em
  `COMPROVACAO/DIAGNOSTICO_SYNC_R21Z15.txt` quando o operador atualizar.
- Incluída regressão com a linha literal do TXT fornecido e o bloco de
  12h25, verificando: parser com 11 itens, as duas vinhetas, troca musical,
  restauração, NO AR preservado e PENDENTE com duração zero.

## Como testar no Windows

1. Extraia o ZIP integralmente para uma pasta NOVA.
2. Execute `GERAR_EXE_WINDOWS.bat` para compilar (exige MSYS2/Qt6 instalado).
3. Isole fisicamente a saída AR do transmissor antes do teste.
4. Confira se o Catarina está lendo `GRADE/22-11-2026.txt` configurado.
5. Em um bloco FUTURO, substitua uma música e acrescente uma vinheta no
   início e outra repetida mais adiante. Salve o TXT.
6. Clique ATUALIZAR GRADE AGORA e confirme a ordem. Não deve surgir outra
   cópia não solicitada; as mudanças posteriores seguem o TXT.
7. Para recuperar duplicações já gravadas, use RESTAURAR BLOCO FUTURO PELO
   TXT (selecione o bloco e confira os avisos antes de confirmar).

## Limitação de validação

O núcleo C++ e o parser foram testados em Linux. O EXE, a interface Qt6,
os arquivos registrados no Acervo da rádio e o sistema de áudio real
precisam ser validados no Windows. Esta entrega NÃO é um executável pronto.
Não troque o aplicativo oficial antes de completar o teste isolado.
