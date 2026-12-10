# Catarina Automacao FM — REV6.13.5

Base: REV6.13.4 (nomes personalizados de blocos aprovados). Foco: onda, transicoes e latencia de edicao.

- O decoder da onda superior possui thread propria de baixa prioridade. Prioriza o audio atual, pre-analisa o proximo quando livre, preserva ate 8 resultados em memoria e invalida os resultados por caminho, tamanho e data de modificacao. Durante a analise exibe somente a parte efetivamente decodificada. Falha na onda nao comanda o motor AR.
- Consulta operacional do Acervo por indice de caminho, com recarga ao mudar tamanho/data do cadastro. Consulta excepcional de caminhos alternativos (links/junctions) com indice separado; caminhos diretos prevalecem. Reutilizacao em arrastar, dados de mixagem e marcadores. Nenhuma mudanca intencional nos tempos globais ou marcadores individuais.
- Edicao: conserva cartoes AGORA/PROXIMO se identidade, tipo e linha coincidirem; evita substituir celulas equivalentes e redimensionar linhas sem mudanca.
- Repositorio diario: geracao previamente verificada pode ser conferida por SHA-256 de cada arquivo e comparacao exata do manifesto, sem reconstruir a geracao em memoria. Manifesto novo/desconhecido ainda exige validacao completa; conflito, corrupcao e bloqueios continuam protegidos. A serializacao dos blocos e reutilizada no espelho legado. Salvamento oficial ainda sincrono, sem alterar o formato dos dados.
- Mantidos os nomes de bloco no TXT e faixa vertical, cinco saidas, protecao AR e recuperacao de vinhetas da GRADE/MAPA.

## Instalacao e verificacao
Extraia em pasta separada e execute GERAR_EXE_WINDOWS.bat. O executavel identificado sera CatarinaFM_R21Z18F_REV6_13_5_ONDA_EDICAO_TRANSICOES.exe. Guarde a REV6.13.4 para retorno. Nao apague os dados operacionais.

Verifique fora do ar: abrir uma musica longa, mudar para outra, conferir a onda do proximo audio; arrastar/excluir/incluir itens da GRADE e do MAPA em blocos distantes e proximos; testar marcadores, vinhetas e comerciais; conferir salvar e recarregar. Use o monitor de desempenho e o log PERF_GRADE para medir os tempos reais.

## Validacao disponivel
89/89 testes automatizados sem Qt aprovados no Linux. A interface Qt, o teste de repositorio Qt (incluindo a verificacao de corrupcao no caminho cacheado), a decodificacao, audio fisico e ganhos reais de latencia nao foram executados no Windows neste ambiente. A compilacao Windows local deve executar os testes Qt selecionados antes de publicar o EXE. Nenhum EXE foi gerado ou enviado ao GitHub. A atualizacao visual ainda nao e integralmente granular e a gravacao oficial ainda e sincrona.
