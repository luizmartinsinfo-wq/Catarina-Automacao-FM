# Catarina Automação FM — REV6.8.2 — volume real TTS
Base: REV6.8.1, com correção de compilação preservada.

## Voz da GRADE
- Retirado o limitador por pico global do WAV TTS. Nenhum pico pode reduzir o arquivo inteiro.
- Ganho de 0 a +24 dB, padrão +12 dB. Compressor opcional separado, sem limitador.
- PCM16 tem faixa finita: amostras que ultrapassarem 0 dBFS saturam, sem atenuar o restante. Ganho excessivo pode causar distorção; consulte DETALHES (RMS antes/depois e percentual de amostras saturadas).
- A geração de novo WAV aplica os ajustes. Não altera WAV já pronto, nem música ou comercial. Não muda o módulo de exportação de mixagem comercial do Estúdio.

## Trilha TTS
- Volume de -42 a 0 dB (100% do sinal original em 0 dB, respeitando master AR). Padrão -10 dB; ducking padrão 0 dB (desativado).
- A pasta/arquivo configurado continua salvo. Novas chaves QSettings para os três controles de nível adotam os novos valores iniciais, sem apagar os anteriores. Preservadas a escolha do compressor e a configuração de Hora Certa.
- Os níveis de trilha são lidos no início de cada locução; não exigem nova síntese. Ajuste individual por programa segue pendente.

## Teste
Extraia em pasta nova. Execute GERAR_EXE_WINDOWS.bat (o EXE identificado será CatarinaFM_R21Z18F_REV6_8_2_TTS_VOZ_TRILHA_HORA.exe).
Configurações da Automação > Programação da Rádio > Voz TTS e trilha de fundo. Comece em +12 dB, trilha -10 dB, ducking 0 dB. Gere novamente uma locução; compare com música e comercial em saída isolada do transmissor. Se precisar, teste +15/+18 dB e trilha -6 dB; verifique saturação e reduza ganho se distorcer.

Testes C++20 locais sem Qt: processamento PCM16 (ganho progressivo, pico isolado com compressor desligado, contagem de saturação, WAV inválido), identidade TTS e validade/prompt/Hora Certa aprovados. Qt6/Windows e escuta real não testados neste ambiente.
