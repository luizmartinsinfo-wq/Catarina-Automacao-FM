# Homologação 1.0.11 — TTS e GRADE

Candidato, não instalar no computador em operação antes da homologação.

- Gerar locuções comuns para hoje, amanhã e datas até D+6 presentes na GRADE; conferir texto, DATA_ISO e DATA_ATUAL.
- Conferir que mudança de cadastro, locutor, modelo, clima, previsão de horário, sincronização TXT e reinício não regeneram WAV já publicado; verificar SHA-256 antes/depois.
- Atualizar manualmente um TTS pronto; induzir falha de rede, falha de geração, acesso negado ao antigo WAV e falha ao publicar a GRADE. Verificar preservação do antigo caminho, WAV, job e manifesto; verificar reabertura e pré-carga.
- Substituir WAV PCM por arquivo válido, inclusive quando o arquivo de origem é o WAV atual. Verificar duração, identidade, data, proteção e persistência. Recusar WAV inválido, Hora Certa, histórico e NO AR.
- Testar TTS que contém data incorreta, job/manifesto divergente, WAV alterado e manifesto ausente. Não autorizar áudio de outra ocorrência.
- Conferir Hora Certa próxima ao minuto real, não travar no minuto previsto antigo.
- Duplo clique em atalho insere uma ocorrência na seleção; botão direito abre editor; arraste continua operando. Conferir inserção antes do ponto selecionado.
- Arrastar itens para cima/baixo, manter cursor perto das bordas; conferir rolagem contínua, indicador e restrições de histórico/NO AR.
- Rodar suíte anterior e conferir que os recursos da 1.0.10 permanecem intactos.
