# REV6.13.14A — Correção do editor de marcadores
Base: REV6.13.14. Correção orientada pelo vídeo de 03/12/2026.
- Cálculo contínuo de tempo por quantidade de amostras PCM decodificadas, independente de timestamps do buffer. O desenho não repete o último pico na região ainda não decodificada. Indicador de progresso e análise incompleta; suporte ao formato UInt8.
- Comandos de marcação e zoom acima da onda; título simplificado; controles de valores abaixo. Alças nas bordas da onda para arraste; clique no corpo navega, seek enviado ao player ao soltar o mouse.
- Refrão: início posterior ao final anterior cria novo intervalo padrão (limitado ao fim do áudio). Final inválido conserva o último final válido, com aviso discreto. Botão OUVIR/PARAR REFRÃO alterna durante a reprodução.
- Sem mudança no motor AR, formatos de armazenamento, regras de mixagem ou arquivos de áudio. Carimbo de vinheta, detecção automática de refrão e integração TTS permanecem pendentes.
- Validação local: 5/5 testes CTest do núcleo em Debug, incluindo novo teste de relógio PCM e limites de refrão. Não foi compilada a GUI Qt nem testado áudio real Windows neste ambiente.
- Compilar com GERAR_EXE_WINDOWS.bat; validar primeiro fora do AR. Abrir a mesma música do vídeo (Alex Warren — Ordinary), conferir onda até o final, navegar pelo corpo, arrastar as alças, marcar e ouvir refrão e salvar/reabrir. Se a análise ainda ficar incompleta, anotar o texto do indicador e o backend de áudio.
