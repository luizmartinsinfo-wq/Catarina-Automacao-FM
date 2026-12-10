# Catarina Automação FM — R21Z18F REV6.8.1 (teste)

Base: R21Z18F REV6.7, mantendo o caminho de produção/reprodução TTS obtido na REV6.4/REV6.5.
**Pacote de código-fonte. Nenhum executável Windows foi criado aqui.**

## 1 — Potência da voz TTS

Acesso: **Configurações > Programação da Rádio > Voz TTS e trilha de fundo**.
- **Ganho** de 0 a +12 dB (inicial +6 dB).
- **Compressor** ligado por padrão. **Limitador de pico** permanece ativo para impedir saturação PCM.
- Volume individual de 50–150% do **locutor sintético** (campo já existente na aba Locutores do Estúdio TTS) passa a participar do processamento.
- O DSP é aplicado em memória ao WAV recebido do Google, ANTES da gravação atômica e do hash do manifesto. Não requer outra chamada à API. Um WAV já gerado fica inalterado até o usuário mandar **Gerar / Atualizar**.
- O processamento é compatível com WAV PCM16 mono/estéreo. Para outros formatos, o gerador conserva o WAV original, sem corrompê-lo.

## 2 — Trilha de fundo para TTS

Na mesma seção, escolher uma **pasta** (sorteio de arquivo) OU **arquivo de áudio** (trilha fixa), ou deixar desativada.
- Volume da trilha: padrão -24 dB.
- Ducking: padrão -14 dB enquanto a voz fala.
- Intro/outro e loop executados pelo **ProgramBackground**, que já era integrado à saída AR e possui controle separado de volume. Não mistura os áudios nem retoca WAV.
- Se não encontrar trilha válida, a voz TTS continua sozinha. As configurações de programas e músicas permanecem intocadas.

## 3 — Hora Certa preparada antes da entrada

- Nova opção: **1 a 3 áudios antes** (padrão: 2).
- Usa a posição REAL na sequência, o tempo restante da mídia no ar e durações dos arquivos intermediários; no máximo 5 minutos de previsão.
- Se houver pausa, trilha em loop ou duração desconhecida, não inventa horário: espera informação melhor.
- Um WAV já validado não é regravado a cada varredura quando o horário previsto permanece próximo (2 min).
- Tolerância de execução de até aproximadamente 3 minutos, como solicitado durante os testes; o objetivo é não perder a locução por pequenas diferenças.
- Se a previsão se afastar mais de 2 minutos, o sistema pode gerar uma nova hora; sempre teste sem transmissor até validar.

## 4 — Identificação visual

- Na GRADE, o título passa a mostrar **PROGRAMA — BLOCO**, quando essa vinculação está cadastrada.
- DETALHES mostra ganho, compressor e situação da trilha do TTS.

## Teste recomendado no Windows

1. **Faça backup** do arquivo `catarina_tts_dados_v5.json` e mantenha a REV6.7 instalada separadamente.
2. Extraia este ZIP numa pasta nova e execute `GERAR_EXE_WINDOWS.bat`.
3. Confirme o EXE `dist/CatarinaFM_R21Z18F_REV6_8_1_TTS_VOZ_TRILHA_HORA.exe` e deixe a **saída AR isolada do transmissor**.
4. Em Configurações > Programação da Rádio, deixe ganho +6 dB, compressor ligado, selecione pasta de trilhas, trilha -24 dB e ducking -14 dB.
5. Escolha um RECADOS ou ABERTURA e execute **Gerar / Atualizar**. Compare pré-escuta com voz anterior e confira no DETALHES se há "Voz processada". Depois teste reproduzir na GRADE.
6. Coloque uma Hora Certa após 1–2 músicas com durações conhecidas; confira a preparação antecipada e a reprodução real.
7. Compare volumes com o medidor e audição, verificando se o compressor não está agressivo e se o BG não encobre as sílabas.

## Validações executadas neste ambiente

- Compilação + execução dos 3 executáveis de teste do núcleo relacionados ao TTS: identidade, validade, processamento de voz.
- O teste de processamento verifica ganho real em PCM16, integridade do RIFF/WAVE, limite de pico e preservação do arquivo em formatos inválidos.
- **Não foi possível compilar a interface Qt6 nem testar as saídas de áudio e a integração Google no Windows.** Estes itens permanecem experimentais.
- A compilação geral do núcleo foi iniciada, mas excedeu a janela disponível no ambiente; não é apresentada como aprovada.
