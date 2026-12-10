# CATARINA AUTOMAÇÃO FM — REV6.14.9D

Candidata à homologação operacional. Base: REV6.14.9C — FORÇA REAL. Não é uma versão homologada para uso definitivo no AR.

## Instalação
- Guarde a 9C como reserva e faça backup das configurações e programação.
- Extraia este ZIP em uma pasta nova. Execute GERAR_EXE_WINDOWS.bat. O executável esperado é CatarinaFM_R21Z18F_REV6_14_9D.exe na pasta dist.
- Teste fora do AR, com saída de áudio independente. Não substitua o executável em funcionamento.

## Configurações > Playlist e Mapa > Horários Fixos
- FIXO rígido (!): interrompe a sequência e entra no horário. Ex.: !21:00 (A VOZ DO BRASIL), com o código do áudio ou streaming cadastrado no bloco. O horário semanal não é alterado automaticamente.
- FIXO flexível (~): espera o término do áudio atual após o horário, ou corta ao atingir a tolerância máxima. Padrão geral: 120 segundos; selecione sempre aguardar o fim para não usar limite. Ex.: ~12:00.
- Horário normal: sem sinal. Os dois tipos de FIXO são barreiras que impedem a entrada antecipada do bloco. O FIXO rígido tem prioridade no mesmo minuto; somente um disparo por slot de data/horário. Se ambos forem do mesmo tipo, preserva-se a prioridade operacional do MAPA.
- Disparo durante pausa programada: opção ativa por padrão; o STOP e a pausa manual continuam protegidos. O disparo normal depende da automação ativa, do relógio correto, da saída AR autorizada e de registro de horários utilizável. A janela de reconhecimento inicial de um disparo é de 5 segundos; não dispara retroativamente após atraso prolongado/reinício. Um flexível já armado pode aguardar sua tolerância.
- Clique direito no cabeçalho de um bloco futuro: HORÁRIO NORMAL, ! FIXO RÍGIDO, ~ FIXO FLEXÍVEL, VOLTAR A SEGUIR O TXT. O ajuste local vale para aquele bloco e data, persistido no plano; para repetir, altere o modelo semanal. Para voltar ao TXT, use a última opção e confira a sincronização. A conta deve ter permissão administrativa.
- Sincronização do TXT: alterações de FIXO em blocos futuros podem ser aplicadas no mesmo dia pela atualização configurada (padrão 30 s). Se desejar conferir imediatamente, use ATUALIZAR GRADE AGORA com o TXT diário salvo. O bloco já iniciado e os horários vencidos são protegidos.
- Cabeçalho vermelho = rígido; amarelo = flexível; o indicador do próximo FIXO apresenta data, hora, origem e contagem. Não há aviso sonoro no AR. Histórico de saltos identifica PULADO e INTERROMPIDO, preservando os registros e os arquivos. A exibição na interface, persistência e áudio real devem ser homologados no Windows.

## Testes práticos prioritários
1. Em um ambiente fora do AR, deixe uma música longa tocando. Marque um bloco para daqui a dois ou três minutos como flexível. Se a música terminar antes da tolerância, o bloco entra após ela, sem iniciar outro áudio durante a espera. Teste também o vencimento da tolerância.
2. Repita com FIXO rígido: deve cortar ao chegar o relógio, sem fade antecipado. Confira os itens pulados e o áudio interrompido.
3. Altere a exclamação ou til no TXT de hoje para um bloco futuro. Confirme a mudança no indicador e cabeçalho, sem reiniciar.
4. Teste a retirada do FIXO antes do horário, o MAPA, a pausa programada, o STOP manual e a ausência de disparo duplicado.
5. Teste a virada da meia-noite e o conflito de GRADE/MAPA no mesmo minuto. Para Voz do Brasil, utilize !21:00 e confira a duração/retorno às 22h no cadastro da fonte e programação.
6. Confirme ganho individual e por pasta, proteção de fala, botoneira, streaming e áudio na saída AR antes da troca oficial.

## Validação
14 testes selecionados do núcleo C++ aprovados no Linux; 60 verificações específicas da revisão 9D e 46 do FIXO anterior. Os arquivos do motor de processamento sonoro, incluindo audio_processing.hpp, permanecem idênticos aos da 9C. Não houve compilação da GUI Qt/Windows nem teste de áudio ao vivo neste ambiente. Não foi gerado EXE. Consulte RESULTADO_TESTES_REV6_14_9D.txt.
