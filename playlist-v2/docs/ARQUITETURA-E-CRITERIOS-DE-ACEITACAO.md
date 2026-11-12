# Catarina Automação FM — Novo núcleo da playlist V2

## Decisão

Não reconstruir o produto. Substituir **somente a lógica de gerenciamento da playlist**.
Congelar o layout XAML, o motor de áudio e as funções de TTS, leitura, botões,
pré-escuta, saídas e marcadores. A 8.5.6 continua disponível como referência;
esta ramificação **não produz EXE**.

## Problema observado

A playlist antiga usa cópias diferentes do plano, projeção visual virtualizada,
journal de edições, blocos previamente preparados e fila do AR. Um cartão é
identificado pela posição dentro do bloco, que muda depois de remover/mover.
Releitura assíncrona pode reapresentar uma cópia antiga, fazer áudios excluídos
parecerem mover de bloco e gerar a mensagem "o cartão mudou durante a atualização".

## Fonte única de verdade

`playlist-v2.json` é um documento transacional com revisão global e por bloco:

- `BlockId`: data, hora nominal, MAPA/ GRADE, arquivo de origem, ocorrência;
- `PlaylistItem.Id`: GUID durável, independente de código ou posição;
- `OperatorEdited=true`: excluiu o último item? O bloco vazio fica registrado
  como exclusão intencional (não pode reaparecer na próxima leitura TXT);
- `SourceFingerprint`: versão do arquivo GRADE/MAPA que originou o bloco;
- `PendingSource...`: mudanças externas que conflitam com uma edição no Estúdio
  são apontadas, **nunca aplicadas silenciosamente**;
- `Receipts`: trilha de quem alterou a lista e em qual revisão.

Escritas por processos diferentes usam mutex nomeado no Windows e gravam em
arquivo temporário, `Flush(true)`, substituição atômica e backup. Se o arquivo
atual ficar corrompido, a leitura **falha explicitamente**: carregar backup
antigo sem intervenção ressuscitaria áudios excluídos.

## Operações

- Inserir e excluir pelo GUID do item, não pelo índice ou DataGridRow;
- Mover dentro do mesmo bloco e entre blocos pelo GUID, com verificação das
  revisões do bloco de origem e destino;
- Excluir um item já ausente é idempotente, sem atingir a música da posição;
- Limpar o último item mantém um bloco vazio persistente;
- PAUSA é um item explícito, com GUID, que pode ser removido como qualquer item;
- O plano publicável omite os blocos vazios;
- Para horários iguais, ordenar MAPA antes de GRADE;
- Se um arquivo TXT externo altera um bloco **editado**, apresentar conflito e
  preservar a edição do operador até haver decisão explícita.

## Regra de integração com o motor do AR

O novo núcleo não escreve no player, nos buffers ou nos dispositivos de áudio.
O adaptador futuro receberá um **snapshot imutável** do plano e o cotejará com
o estado real de fila do motor. Editar um bloco que já contém itens no AR exige
protocolo separado de remoção/posição na fila; não se deve confundir horário TXT
com hora prevista de execução. O tocando agora nunca muda como consequência de
uma edição futura.

## Integração com Catarina Grade e Catarina Mapa

Grade/Mapa não devem mais modificar um TXT e presumir que o Estúdio reconhecerá
a alteração silenciosamente. Devem usar o mesmo protocolo transacional ou um
adaptador que detecta e sinaliza mudanças externas. A API já recebe a origem
da operação e impede sobrescrita de edições locais. A adaptação real desses
executáveis **ainda está pendente**.

## Testes que bloqueiam a integração

1. Exclusão após inserção ou rolagem não afeta outro GUID.
2. Bloco esvaziado não reaparece após nova leitura TXT e após reabrir.
3. PAUSA excluída não reaparece.
4. Mudança externa em bloco editado gera conflito e preserva itens.
5. Alteração externa em bloco não editado atualiza sem perder IDs preserváveis.
6. Movimentação em bloco desatualizado é recusada sem alterar dados.
7. Dois processos diferentes gravam simultaneamente sem perda de edições.
8. Ordem MAPA → GRADE no mesmo horário.
9. Corrupção do estado nunca carrega um backup obsoleto silenciosamente.
10. Alterações no XAML e nos arquivos da versão instalada são proibidas nesta
    ramificação (verificação no CI).

## Critério real de liberação para o AR

Passar nesses testes **não basta**. Depois serão necessários: adaptador do
Estúdio e Grade/Mapa, testes automatizados de UI WPF com virtualização,
reconciliação com a fila do AR, soak test de 24 horas com saída de áudio de
laboratório, reinicialização, horários rígidos, repetição de pausas e ensaio
completo de rollback. Nenhuma versão será apresentada como pronta para o AR
antes da confirmação desse conjunto de testes no Windows.

## Status

**FASE 1 — núcleo isolado**, sem alteração do executável atual.