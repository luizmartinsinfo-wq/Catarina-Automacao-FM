# Hora Certa Nativa — contrato para próxima implementação (sem IA)

- O comando de GRADE previsto é `HORA_CERTA`, a registrar como item/ação nativa e arrastável. Não dependerá de Gemini, ElevenLabs, rede ou arquivos de voz gerados na hora.
- O horário deve ser capturado **na entrada real do comando na execução**, do relógio local do Windows, nunca da hora prevista no TXT e nunca na pré-geração da playlist.
- Um pacote de voz conterá gravações de frases/partes (horas, minutos e ligações) cadastradas e verificadas antes da entrada no ar; vozes e versões serão personalizáveis. Não inventar um arquivo substituto nem converter automaticamente um áudio faltante em outro.
- Exemplo: programado para 14:30 mas efetivamente disparado às 14:32 => anunciar **14:32**.
- No caso de pacote incompleto, não abrir um player sem duração, não travar nem silenciar AR; registrar ocorrência e seguir o fluxo seguro definido pelo operador.
- A inserção futura deve respeitar ID estável da ocorrência, edição diária, pausas, FIXOs e reabertura do programa. O comando não pode aparecer como áudio comum na sincronização de TXT.
- Trilha opcional e transições seguirão as regras globais da Central de Mixagem, com exceções por comando; execução de todos os trechos deve ser tratada como sequência atômica.
- Preferir configuração manual de pronúncias (ex.: uma hora, meio-dia, meia-noite) para cada voz; validar se todas as gravações existem antes de executar.

**Status na V0.15.0: especificação, ainda não implementado para reprodução.** TTS inteligente permanece por último, conforme combinado.
