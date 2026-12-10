# REV6.12.7 — Vinhetas GRADE e MAPA

Base: REV6.12.6. Correção pontual: o resolvedor permitia recuperar os IDs órfãos de vinhetas apenas na GRADE, embora o MAPA também use o comando VHT. O cadastro fornecido pelo operador confirma que as duas posições VHT do MAPA de 30/11 às 12:25 apontavam para os IDs antigos, cujos nomes e assinaturas correspondem aos registros de VINHETAS GERAL.

- Estende a recuperação por ID histórico e código individual ao MAPA, exclusivamente pela rotina de vinhetas recadastradas da REV6.12.6. Exige pasta ativa com o prefixo original, nome e assinatura correspondentes, destino disponível e sem ambiguidade. Staging verifica a assinatura física.
- Estende o reparo de caminhos antigos de vinhetas persistidas aos blocos MAPA futuros, com as mesmas proteções e backup da REV6.12.6. Não modifica comerciais, ordem, duração ou IDs de ocorrência.
- Atualiza a versão do resolvedor para nova sincronização TXT, permitindo substituir marcadores pendentes com os arquivos resolvidos, respeitando os bloqueios já existentes.
- Não amplia as regras de fallback por pasta renomeada da GRADE ao MAPA. Não altera o rodízio Cnnn, o motor de áudio, TTS, performance ou a configuração de grupos. Não implementa inserção automática de vinhetas pontes.
- Os arquivos reais do operador não integram este pacote.

## Teste Windows
Faça backup integral das configurações e da programação. Extraia em pasta nova e execute GERAR_EXE_WINDOWS.bat. Feche a revisão anterior antes de iniciar a nova com as configurações da instalação. Com reprodução parada e fora do ar, execute ATUALIZAR GRADE AGORA, confira um próximo MAPA completo (vinheta de abertura, comerciais, vinheta de encerramento) e reproduza. Não apague sorteios ou recadastre arquivos. Se houver bloco protegido, não force substituição sem verificar as edições locais; envie as ocorrências atuais.

O teste automatizado usa arquivos sintéticos e simula a mudança de pasta e as referências pendentes. Não foi executada a interface Qt, compilação Windows nem reprodução dos MP3 reais neste ambiente. A permanência de outros arquivos ausentes ou blocos protegidos não é descartada.
