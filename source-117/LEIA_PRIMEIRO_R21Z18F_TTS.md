# CATARINA AUTOMACAO FM — R21Z18F TTS UNIFICADO

**Base:** arquivos integrais R21Z18E fornecidos pelo operador e usados como referencia testada no Windows.
**Integracao:** aplicacao conservadora do patch R21Z18F (GRADE + BOTONEIRA), e embutimento do produtor Catarina TTS V6.5 no MESMO projeto/EXE.

## O que muda

- Um unico programa `CatarinaAutomacaoFM.exe`. A aba `TTS` no painel da botoneira inclui um botao `ABRIR PRODUCAO TTS` que abre o produtor completo no mesmo processo, sem exigir `CatarinaTTS.exe` externo.
- A geracao automatica por comandos `TTS_*` na GRADE usa `CatarinaAutomacaoFM.exe --catarina-job <arquivo>`, como subprocesso do PROPRIO executavel (sem tela de produtor e sem bloquear o AR). Nao executa um segundo aplicativo instalado.
- O produtor TTS mantem o cadastro dos locutores, programas e prompts no `catarina_tts_dados_v5.json` do TTS V6.5. No Windows usa `%LOCALAPPDATA%\Catarina FM\CatarinaTTS\catarina_tts_dados_v5.json`. As chaves ficam no Gerenciador de Credenciais Windows, nao no codigo ou JSON.
- `TTS_*` em TXT de GRADE cria item identificado por ocorrencia. O codigo nao eh convertido no MAPA.
- WAV da GRADE so fica PRONTO se hash da assinatura E do arquivo coincidir com manifesto; arquivo antigo/desatualizado nao pode ir ao AR. A ausencia de TTS bloqueia a automacao para revisao, em vez de pular silenciosamente.
- Producao manual salva em pasta, nome e WAV/MP3 escolhidos pelo operador. MP3 no produtor usa FFmpeg; quando indisponivel, use WAV. A gravacao automatica de GRADE utiliza WAV. Nenhum envio automatico ao MAPA esta habilitado. Para colocar no MAPA, o operador importa o arquivo pelo cadastro de comerciais existente.
- Base R21Z18E nao foi alterada; este pacote eh uma copia para teste. A R21Z18F utiliza pasta de dados e instancia separada; na primeira inicializacao copia apenas os cadastros e a programacao validada da R21Z18E, sem grava-la.

## Gerar EXE Windows

1. Extraia todo o ZIP numa pasta NOVA, longe da versao usada no ar.
2. Com MSYS2/MinGW64 e Qt 6.8+ previamente instalados, execute `GERAR_EXE_WINDOWS.bat`.
3. Veja `COMPILACAO_WINDOWS_LOG.txt`; so existe sucesso se `dist\CatarinaFM_R21Z18F_TTS_UNIFICADO.exe` e as DLLs obrigatorias existirem.
4. Se a compilacao falhar, envie o log. Nao substitua o EXE R21Z18E no ar.

## Teste operacional obrigatorio

- Manter AR fisicamente isolado. Abrir a aba `TTS`, clicar `ABRIR PRODUCAO TTS`, cadastrar locutor e chave Google no Gerenciador de Credenciais, criar programa/prompt e salvar com `codigoGrade` (p.ex. `TTS_AC_01`).
- Voltar a aba TTS, atualizar atalhos e inserir na GRADE futura. Ver `GERANDO TTS` e depois `TTS PRONTO`, validar WAV na PRE-ESCUTA. Testar ausencia de chave, falha de rede, identificacao de musica ausente, persistencia apos reinicio, inclusao por TXT e a protecao de AR.
- Exportar produtor para WAV e MP3 (com ffmpeg.exe disponivel), mudando nome e pasta; verificar que nenhum arquivo entra no MAPA automaticamente.
- Revalidar grade, pontualidade, arrastar Hora Certa, VU, mixagem AR/pre, hora certa nativa, transicoes, recuperacao/backup da R21Z18E.

## Estado de homologacao

FONTE INTEGRADA — os testes de nucleo Linux C++ (sem Qt6) sao executados neste ambiente conforme relatorio entregue. A GUI Qt6, a geracao real Google, MP3 e EXE Windows nao podem ser declarados homologados sem compilacao e teste no Windows. **Nao usar no transmissor sem esses testes.**
