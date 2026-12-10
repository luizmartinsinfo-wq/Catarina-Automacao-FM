# Catarina Automacao FM R21Z5 — GRADE do dia por nomes em uma linha

- GRADE/dd-mm-aaaa.txt: cada horario e uma linha; nomes exatos do arquivo (sem extensao) e comandos separados por virgulas.
- Exemplo: `00:00 Leonardo - Amanha, VHT, Bruno e Marrone - Transito Parado, VHT`
- O exportador escreve os audios com seus titulos reais, nunca com os codigos de cadastro.
- VHT, MUSIC, HORA_CERTA, HC_CARLOS, HC_JULIA e PAUSA continuam funcionando como comandos se voce os incluir.
- Quando um nome de musica tiver virgula, coloque entre aspas: `00:25 "Artista - Amor, meu amor", VHT`.
- A leitura aceita tambem o TXT antigo (um item por linha) e os modelos GRADE/MAPA permanecem inalterados.
- A atualizacao do TXT do dia continua seguindo a verificacao de 30 segundos, preservando a musica no ar e o historico.
- Na tela GRADE > Gerar para data de hoje, se o arquivo ja existe, escolha **Gerar novamente (com backup)** para converter a partir da Playlist salva. O TXT anterior fica em `BACKUP_GRADE_TXT/` fora da pasta GRADE.
- Nomes duplicados de arquivos diferentes sao ambiguos; nao escolhemos a gravacao errada. Prefira titulos de arquivo distintos (ou use codigo individual nessa excecao).
- Para gerar EXE no Windows: `GERAR_EXE_WINDOWS.bat`; valide isolado do transmissor.
- Este pacote inclui codigo fonte completo; Qt6 GUI precisa ser compilado no Windows.
