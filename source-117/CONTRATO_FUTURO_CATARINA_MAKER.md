# CONTRATO CATARINA MAKER → CATARINA AUTOMACAO FM

1. JSON operacional (`programacao_diaria`): consulta **somente leitura** no Maker, nunca modificar ou sobrescrever (tem manifesto/hash e estado de execucao).
2. Fontes compartilhadas: Cadastro do Acervo (codigos de pastas e audios), `GRADE/*.txt` e `MAPA/*.txt` modelos. Maker deve reconhecer quando modelos mudarem.
3. Saida editavel do Maker: um unico arquivo `GRADE/dd-mm-aaaa.txt`, sem prefixo e sem subpasta; UTF-8, salvo atomicamente (arquivo temporario + replace).
4. Formato igual ao lido pelo Automacao: linha `HH:MM` para bloco musical, linhas recuadas para cada item, contendo codigo de pasta, codigo individual, nome `Artista - Musica` ou `PAUSA`. `!HH:MM` sinaliza bloco fixo.
5. Prioridade: TXT por data quando existe; se ausente, modelo do dia da semana. MAPA possui modelo proprio separado.
6. Alteracao do modelo nao apaga uma programacao personalizada: apenas perguntar para mesclar alteracoes em blocos nao personalizados.
7. O Automacao verifica TXT a cada 30s por padrao e atualiza futuros, mantendo AR/historico protegidos.
8. Sorteios fixados permanecem ate alteracao explicita; duplicidade de mesma faixa no TXT e intencional.
9. Nome de musica ambiguo entre dois arquivos: nao adivinhar. Usar codigo individual para distinguir.
10. Grupo HORA CERTA existe no Cadastro/Acervo. Comando TTS `+HC` ainda nao tem gerador de voz integrado.

Esta e uma especificacao de interoperabilidade; **Catarina Maker nao faz parte deste ZIP**.
