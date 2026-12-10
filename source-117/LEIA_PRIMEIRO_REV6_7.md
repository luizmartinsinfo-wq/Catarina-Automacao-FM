# Catarina Automacao FM - R21Z18F REV6.7 - Fonte para Windows

## O que mudou nesta revisao

- **Programas**: usa o leiaute iniciado na REV6.6: poucos programas na lista compacta superior esquerda; blocos/falas na lista maior inferior esquerda.
- **Configuracoes**: duas colunas: APIs/modelos/testes de um lado e **Dados da Radio / Equipe real** do outro, com botoes menores.
- **Dados da Radio**: nome, frequencia, slogan, WhatsApp, telefone, endereco, site, Instagram e outras redes. Salve em **SALVAR DADOS DA RADIO**.
- **Equipe real**: perfis de apresentadores reais: nome, funcao, programas e observacoes. Salve no botao **SALVAR** da aba Equipe real. Nao confundir esse cadastro com o de vozes sinteticas do Google.
- **Programas**: campo para selecionar o apresentador real do programa; vinculo opcional e separado da voz Google do bloco.
- **Ajuda de variaveis**: botao discreto **Variaveis do prompt** nos prompts do programa, de comandos, blocos e instrucoes de producao. Clique para inserir no cursor, sem digitar a chave toda.
- **Gerador da GRADE**: substitui variaveis institucionais do JSON, alem das variaveis de data/hora/musicas existentes.

## Variaveis disponiveis

Tempo: {DATA_ATUAL}, {HORA_CERTA}, {HORA_PROGRAMADA}.
Grade: {MUSICA_ANTERIOR}, {PROXIMA_MUSICA} (quando houver dados confiaveis no contexto da grade).
Radio: {NOME_RADIO}, {FREQUENCIA_RADIO}, {SLOGAN_RADIO}, {CHAMADA_RADIO}, {WHATSAPP_RADIO}, {TELEFONE_RADIO}, {ENDERECO_RADIO}, {SITE_RADIO}, {INSTAGRAM_RADIO}, {REDES_SOCIAIS_RADIO}.
Equipe/programas: {PROGRAMA}, {APRESENTADOR_PROGRAMA}, {FUNCAO_APRESENTADOR}, {PERFIL_APRESENTADOR}, {EQUIPE_RADIO}.

**Nao implementado**: dados reais de varias musicas anteriores ({ULTIMAS_MUSICAS}), noticias atualizadas ({NOTICIAS_ATUAIS}) e drops de fontes externas ({DROPS_ATUAIS}). Estao sinalizados como futuros no menu e nao podem ser inseridos pelo menu por enquanto. A interface nao inventa esses dados.

{CHAMADA_RADIO} alterna formas de citar a emissora, como Catarina FM, Catarina FM 87.9, Catarina e aqui na Radio Catarina. Para atualizacoes em um WAV ja produzido, use **Gerar / Atualizar** no item: as informacoes institucionais nao forcam regeneracao de todas as ocorrencias automaticamente.

## Seguranca e testes

- Base: REV6.6 (que preserva as correcoes de geracao/reproducao da REV6.5); sem alteracoes intencionais no motor AR, Hora Certa nativa ou fluxos de chave de API.
- Dados institucionais e equipe usam o campo `config` no JSON existente; **nenhuma chave de API e gravada no JSON**.
- Nunca apague `catarina_tts_dados_v5.json`. Faca copia do JSON antes do primeiro uso desta versao.
- Nao geramos o EXE aqui. Extraia este ZIP numa pasta propria no Windows 11 e execute `GERAR_EXE_WINDOWS.bat` para compilar localmente. O EXE sera `dist/CatarinaFM_R21Z18F_REV6_7_RADIO_EQUIPE.exe`.
- **Teste com a saida AR isolada do transmissor.** Primeiro confira carregamento dos dados anteriores, depois o cadastro da radio, equipe, prompt e locucao TTS. Compilacao visual Qt6 e execucao real ainda nao foram validadas aqui.

## Testes offline

Dois testes existentes de nucleo TTS passaram: CodigosTtsGradeR21Z18F e ValidadeDiariaTtsR21Z18FRev2. Estes testes nao validam a interface Qt6 nem as novas variaveis em tempo real.
