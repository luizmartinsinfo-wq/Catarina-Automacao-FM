# Catarina Automação FM — REV6.13.7

Base: REV6.13.6A. Compilar localmente com GERAR_EXE_WINDOWS.bat.
Novo executável: CatarinaFM_R21Z18F_REV6_13_7_CABECALHO_DESEMPENHO.exe.

- Cabeçalho horizontal: data, horário nominal, quantidade de itens e duração à direita. O nome personalizado (ou GRADE/COMERCIAL) continua somente na faixa vertical de 20 px e no tooltip. Um `!` ao lado do horário indica bloco fixo.
- Reutilização de células ordinárias quando a apresentação é idêntica. Em mudanças só de cor alternada/paleta, atualizar as cores, não reconstruir células. Status dinâmicos TTS/Hora Certa não entram nesse reaproveitamento. Evita reatribuir horários e tooltips idênticos.
- Regras musicais: padrão para instalações sem escolha gravada é aviso no rodapé; opções já gravadas são respeitadas. Suspensão manual mantém os intervalos e o histórico. Ao selecionar música, uma faixa vermelha de 4 px à direita indica mesma música; laranja indica mesmo artista. Somente linhas visíveis ordinárias; não altera dados, ordem, execução ou cores configuradas. O destaque tem opção independente na Central de Configurações.
- Monitor: inclui tempo total de edição manual (inclusive tempo de confirmação se houver janela) e tempo de verificação musical. Medições reais dependem do Windows.
- Preservados: motor de áudio, onda, identificação vertical, recuperação de vinhetas, proteção AR, persistência oficial e sorteios atuais. O salvamento oficial continua síncrono e a otimização não é uma migração completa para modelo incremental. Sorteios inteligentes automáticos e salvamento oficial em segundo plano ficam para validação específica posterior.

Testes: 8 casos selecionados do núcleo em Linux, GUI desabilitada. A compilação Qt/Windows e a avaliação visual e de latência precisam ser realizadas no estúdio fora do ar. Nenhum EXE produzido. Antes de instalar, preserve a versão e os dados aprovados.
