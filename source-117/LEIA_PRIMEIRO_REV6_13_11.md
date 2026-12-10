# REV6.13.11 — Playlist: seleção consecutiva e previsão incremental
Base: REV6.13.10. Vinhetas pontes continuam adiadas.

## Proteção de edição e rolagem
- Clicar, navegar, rolar, arrastar ou editar a playlist durante reprodução suspende o seguimento automático do NO AR por 30 segundos. Cada nova interação reinicia o prazo. Arraste em curso e diálogo modal impedem o retorno automático.
- A janela de programação conserva a ocorrência de referência e a posição visual é restaurada por ID de item/bloco e deslocamento, não apenas pelo número da linha. Os cartões AGORA/PRÓXIMO continuam acompanhando a reprodução. A proteção é somente visual: o áudio e a programação seguem normalmente.
- Depois de 30 segundos sem atividade (ou após o fim de uma interação longa), volta ao NO AR. T/Centralizar continua imediato. A consulta explícita IR À HORA/FIXO permanece manual até haver interação; a edição nessa consulta também arma o retorno.
- O prazo inicial foi escolhido como 30 segundos; nesta revisão não há controle nas configurações. A validação do temporizador e dos eventos Qt ainda deve ser feita no Windows.


- Após exclusão bem-sucedida e commit oficial, o sucessor é selecionado por ID de ocorrência, inclusive quando pertence ao próximo bloco. Blocos vazios são ignorados. Se não houver sucessor visível, nenhuma linha é selecionada, para evitar exclusão involuntária de item anterior. Mantém a rolagem se possível e devolve o foco à playlist. Delete não altera o NO AR nem o histórico, e não exclui arquivos.
- Cache incremental dos perfis/marcadores visuais por ocorrência, caminho, tipo e duração: alterações de ordem não recalculam todos os marcadores; entradas removidas saem do cache. Mudanças nas fontes de marcação, catálogo, mixagem ou duração sondada invalidam os valores. A previsão de ordem/horários ainda é recalculada quando a programação muda.
- Sondagem de duração evita repetir verificação de existência/leitura para arquivos já consultados.
- O commit do manifesto oficial permanece síncrono, com verificação de integridade e rollback. Não há promessa de latência instantânea; medir PERF_GRADE (SALVAR e VISUAL) no Windows. Nenhuma alteração na mixagem, onda superior ou regras musicais.

## Validar fora do ar
1. Selecione um item futuro e pressione Delete sucessivamente, incluindo a fronteira entre GRADE e MAPA; confirme o próximo item destacado a cada exclusão.
2. Exclua o último item disponível; confira que não seleciona o anterior. Tente excluir NO AR/histórico; operação deve permanecer bloqueada.
3. Arraste e inclua áudios; confira tempos, marcadores, cores, posição da lista e pré-carga.
4. Compare SALVAR/VISUAL no log e no monitor. Se persistir atraso, envie ocorrencias_v099.log e o diagnóstico, sem credenciais.

5. Com o AR tocando, role para um bloco futuro, selecione/mova/exclua itens e aguarde uma transição enquanto edita. A lista deve permanecer na área de edição, com atualização do AGORA/PRÓXIMO. Pare de interagir por 30 s e confira o retorno; teste T e um arraste longo.
