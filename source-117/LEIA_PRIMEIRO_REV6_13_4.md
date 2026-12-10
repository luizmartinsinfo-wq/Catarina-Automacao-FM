# REV6.13.4 — Identificação dos blocos + desempenho
Base: REV6.13.3.

## Nome manual dos blocos no TXT
Digite o nome entre parênteses imediatamente após a hora nominal, antes dos códigos. Ex.:

GRADE: `08:00 (BOM DIA 87) VHT MUSIC MUSIC`
MAPA: `08:20 (APOIOS CULTURAIS) VHT C001 C002 VHT`
GRADE diária com itens recuados: `08:25 (GIRO POR SC)` seguido dos itens.
O nome pode conter acentos e parênteses equilibrados. Nome sem fechamento: erro de leitura, sem publicação parcial. Não interpretar parênteses no meio do nome de uma faixa como cabeçalho. A identificação não altera o ID, tipo, ordem, hora fixa ou códigos. A sintaxe antiga continua aceita. O exportador GRADE preserva os nomes lidos no TXT. O nome é sincronizado em blocos ainda não iniciados, preservando o histórico e bloqueios. No cabeçalho e na faixa vertical de 20 px à esquerda da playlist, usar o nome, conservando o tipo interno e as cores. Tooltip mostra o nome completo, hora e fonte; nomes longos podem ser abreviados na faixa.

## Desempenho
Em exclusão, inserção e movimento manuais, reutilizar a fila já preparada somente quando os IDs, bloco, caminho, código, título, tipo e duração futura continuarem exatamente iguais, e as barreiras da fila forem respeitadas. Qualquer dúvida, loop, operação manual do mixer ou mudança do próximo áudio mantém a reconciliação antiga. O NO AR permanece protegido. O pisca das linhas especiais atualiza apenas as regiões visíveis que o necessitam. A tabela ainda reconstrói as linhas e o manifesto oficial é gravado de modo síncrono. Não foi implementada a gravação assíncrona transacional nem feita medição de latência no Windows.

## Testes e instalação
Dez executáveis de teste do núcleo C++ foram executados com sucesso em Linux, incluindo novo teste de identificação/exportação/sincronização e comparação da fila. O Qt/Multimedia real e a interface precisam ser compilados e validados no Windows. O teste novo está incluído no script de compilação local.
Extraia em nova pasta e use GERAR_EXE_WINDOWS.bat. Preserve a instalação atual como backup. Teste fora do ar, especialmente arrastar, excluir e adicionar perto do PRÓXIMO, e nomes longos durante rolagem. O pacote não inclui EXE compilado. O envio ao GitHub desta revisão não foi feito.
