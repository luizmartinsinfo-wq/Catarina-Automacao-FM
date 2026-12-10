# REV6.14.1 — Playlist e integração TTS/REFRÃO
Base: REV6.14.0. Código-fonte para Windows. Não é um executável compilado.

## Desempenho
- Exclusão com transação local: somente o vetor do bloco alterado é copiado; em falha de publicação, restaura conteúdo, fila, cursor, token e revisão. A função de publicação é síncrona e não pode editar a Timeline nem processar eventos.
- Reordenação simples de linhas comuns: reaproveita as células existentes quando o conjunto de IDs e os spans são iguais, abaixo de AGORA/PRÓXIMO. Movimentos mais complexos usam o caminho anterior.
- Token de mídia separado do token de ordem: mover itens não invalida as informações de marcadores e durações; o ETA continua sendo recalculado. Inserir/excluir/alterar duração invalida o cache de mídia.
- Redesenho dos cartões AGORA/PRÓXIMO passa diretamente pelas linhas conhecidas; hash de WAV TTS tem cache visual limitado a 256 entradas e 3 segundos, condicionado a tamanho e modificação. A validação antes de tocar permanece integral, sem usar o cache visual. Evita ler o mesmo WAV duas vezes por linha.
- Varredura TTS automática não concorre com o timer imediato de previsão após edição. Salvamento oficial, hashes, manifesto, conflito e rollback permanecem íntegros. Movimentos que podem exigir confirmação de regras musicais mantêm a transação com fotografia integral, evitando alterar a grade enquanto um diálogo modal está aberto.

## @REFRAO no TTS
Inserir ao final do texto da locução ou das instruções de geração (se não houver texto manual):
- `@REFRAO` ou `@REFRAO_PROXIMA`: próxima música na ordem da playlist, ignorando outros tipos de item.
- `@REFRAO_ANTERIOR`: música anterior na sequência da playlist (não é consulta independente ao log histórico).
- `@REFRAO(15)` / `@REFRAO_PROXIMA(15)` / `@REFRAO_ANTERIOR(15)`: até 15 segundos, dentro da marcação existente. Limite explícito de 1 a 60 s; não estende a marcação.
Exemplo: `Daqui a pouco, aqui na Catarina, {PROXIMA_MUSICA}! @REFRAO(15)`.
Um comando por locução, anexado ao final do WAV; não é um comando de TXT avulso nem um inserto em posição intermediária. Disponível no menu de tokens do editor de prompts TTS. Manual text has precedence over prompt. Não usar na Hora Certa. O comando exige locução com texto, voz e cadastro válidos. Não pronuncia o token nem envia o áudio musical à API Google. O trecho é preparado localmente, com fade existente e preservação dos canais estéreo; a voz é convertida para a taxa do trecho. A saída combinada é o WAV da ocorrência TTS, não uma nova música no Acervo. Nesta revisão, trilha BG externa do programa é suprimida nessa locução especial para não sobrepor o refrão. Locuções comuns preservam o BG normal.
O trecho usa o início/fim manual ou automático salvo. Se faltar, prepara a sugestão e o WAV em segundo plano, respeitando a prioridade do operador e a marcação desativada. O vínculo com a música e a marcação integra a assinatura da locução; se a música mudar, a geração anterior deixa de ser válida e a nova precisa ser preparada. O TTS dinâmico não é pré-carregado como faixa futura no mixer; ao chegar sua vez é novamente validado. Se faltar áudio válido, aplica a regra de segurança existente dos TTS (não toca o WAV antigo). Em consequência, pode haver uma transição sequencial na entrada da locução especial. O perfil de saída tenta aproveitar o fade de 1 s já gravado no refrão. A precisão da transição depende do teste real Qt/Windows.

## Validação
C++20, Linux, Release, CATARINA_BUILD_GUI=OFF: 102/102 testes aprovados, incluindo comandos e montagem PCM, rollback local, mudança de token de mídia e regressões anteriores. Benchmark isolado de 300 exclusões simuladas com rollback (10080 itens, sem disco ou Qt): 217.041 ms usando cópia completa; 3.76643 ms usando rollback local. Não mede a latência real da interface.
Qt 6.8/Multimedia não disponíveis neste ambiente; não houve compilação GUI, API Google, áudio no Windows nem homologação 24h. O script MSYS2 inclui os novos testes. Nenhum EXE foi gerado.

## Testar em Windows
1. Faça backup e compile o ZIP em pasta separada pelo GERAR_EXE_WINDOWS.bat; teste fora do transmissor.
2. Arraste áudios dentro do mesmo bloco e entre blocos, exclua consecutivamente, insira música e vinheta; confira AGORA, PRÓXIMO, seleção e histórico.
3. Cadastre uma fala TTS com o exemplo acima, deixe uma música depois dela e gere. Escute o resultado: voz seguida apenas do refrão, com fade. Troque a música seguinte e confira que a locução anterior deixa de ser válida. Teste também o comando ANTERIOR, a geração manual e o caso sem refrão.
4. Se houver demora, copie Configurações > Diagnóstico > Monitor de desempenho e as linhas PERF_GRADE/PERF_PREVISAO de ocorrencias_v099.log. O salvamento oficial continua síncrono; não relaxar as verificações sem evidência do gargalo.
