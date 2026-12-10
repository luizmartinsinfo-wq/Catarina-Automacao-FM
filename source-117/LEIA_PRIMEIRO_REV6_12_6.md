# REV6.12.6 — Recuperação de vinhetas

Base: REV6.12.5. Mudança focada em vinhetas cujo cadastro antigo ficou órfão após novo cadastro da pasta com o mesmo prefixo.

- O sorteio fixo VHT mantém o ID histórico no journal. O resolvedor procura o mesmo nome e a mesma assinatura registrada exclusivamente na pasta VINHETA ativa com o prefixo original. A preparação verifica a assinatura do arquivo físico. Não utiliza VP/PONTES como alternativa.
- Códigos individuais antigos também podem ser resolvidos pelo mesmo critério quando o registro antigo continua no catálogo.
- Ao abrir o programa parado, ou ao solicitar ATUALIZAR GRADE AGORA parado, a recuperação de referências persistidas procura o par código/caminho antigo e troca apenas a referência de vinhetas futuras não seladas, preservando IDs de ocorrência, ordem, duração e edições locais. A assinatura física é verificada antes da troca. Não altera o catálogo, o journal ou arquivos de áudio. Não modifica o NO AR, blocos selados ou dias passados. Se o backup ou o commit falhar, mantém a playlist anterior.
- O resolvedor TXT mudou de versão para provocar nova conferência das fontes. Itens pendentes sem caminho dependem da sincronização TXT e das proteções já existentes.
- O log VINHETAS_RECUPERADAS informa a quantidade de referências persistidas corrigidas; VINHETAS_RECUPERACAO_FALHA informa recusa do backup ou da gravação.

## Instalação e teste
1. Backup integral das configurações e programação (inclusive programacao_diaria, catálogo, cadastro de pastas, sorteios e marcadores).
2. Extraia o pacote em pasta nova, execute GERAR_EXE_WINDOWS.bat e teste fora do ar. Não recadastre vinhetas nem apague os sorteios.
3. Feche a versão antiga antes de abrir a nova usando a mesma instalação/configuração. Confirme que VHT aponta para a pasta VINHETAS GERAL e que os MP3 estão lá.
4. Antes do PLAY, use ATUALIZAR GRADE AGORA, confira os próximos itens e teste uma vinheta originalmente programada entre duas músicas. Consulte as ocorrências.

Limites: o núcleo foi compilado e testado em Linux; a interface Qt, o EXE Windows e a reprodução real não foram compilados/testados aqui. A assinatura S1 usa amostras e tamanho, não é um hash integral. Não houve acesso aos MP3 físicos da emissora. A associação de marcadores vinculados ao caminho antigo deve ser conferida na instalação. Não há alteração para vinhetas exclusivamente entre músicas nesta revisão.
