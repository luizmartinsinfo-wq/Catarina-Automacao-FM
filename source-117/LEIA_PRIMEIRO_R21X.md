# Catarina Automação FM — R21X

## Versão completa para teste no Windows (C++ / Qt 6)

Esta versão parte da R21W e reúne as solicitações aprovadas **após o teste da R21W**.
Os arquivos e a configuração da R21W não são alterados por esta instalação.

### 1. Distribuição do Estúdio

- A barra de comandos (Iniciar, Pausar, Próximo, Stop, Volume, Subir, Descer, +Áudio, +Pausa, Centralizar, Excluir) foi transferida para o módulo da **Playlist**, ficando imediatamente acima dos controles de navegação da GRADE.
- **Biblioteca** e **Botões / Leitura** começam agora no topo da área de módulos, aproveitando o espaço vertical liberado pela antiga barra panorâmica.
- A largura dos três docks continua ajustável através das divisórias, conforme a opção de destravar painéis nas Configurações.
- A barra suporta rolagem horizontal ao reduzir o painel da Playlist. As preferências de ícones e atalhos permanecem.
- As quatro métricas do topo e a onda do áudio em execução continuam no lugar aprovado na R21W.

### 2. Mini Playlist / Leitura TXT

- Entrada, trilha e saída ficam em três cartões horizontais clicáveis, exibindo o nome e, quando a biblioteca multimídia oferecer, a duração de cada áudio.
- Cartões adaptam a exibição do título ao redimensionamento da janela.
- Janela com maximização/restauração, inclusive duplo clique na barra de título.
- A− / A+ modificam a fonte real do editor TXT e memorizam o tamanho.
- Rodapé simples com Parar / Retomar Trilha e botão vermelho **Lido / Encerrar**. Retirados os botões redundantes de teste e Fechar inferior.
- Ao chegar ao fim da vinheta de saída, a GRADE avança para seu próximo item. O caminho de mixagem agora agenda atualização imediata dos cartões **AGORA** e **PRÓXIMO**, evitando manter o título do boletim na tela enquanto a música seguinte já toca.
- A trilha continua em loop, com volume padrão configurado para 100% (sem redução automática), até o encerramento da leitura ou parada individual pelo operador.

**Limite conhecido:** transições MIX por marcadores *dentro da Mini Playlist* ainda não foram integradas ao motor de áudio. Essa operação crítica não foi alterada nesta revisão sem validação de hardware. O retorno à GRADE e as transições próprias da GRADE foram preservados.

### 3. Botoneira

- Abas continuam independentes, renomeáveis e com opção de 1 ou 2 colunas por aba.
- +Áudio, renomear aba, 1/2 colunas e Parar Botões agora compartilham a mesma barra compacta **no rodapé**.
- Uma coluna usa toda a largura disponível; duas colunas usam metades equivalentes. Nenhuma coluna escondida pode reservar largura quando o operador muda de 2 para 1.
- Cartões mais proporcionais: ícone grande, nome em até duas linhas, forma de onda baseada no PCM REAL decodificado, preenchimento de progresso na superfície inteira, duração, saída individual e destino após término (GRADE, Acima, Abaixo, Direita, Esquerda, Loop ou Parar).
- Onda não é simulada: quando um formato não pode ser decodificado pelo Qt do Windows, é indicada como indisponível.
- Mantidos: arrastar áudio da Biblioteca/Windows, substituir áudio mediante confirmação, arrastar cartões para reorganizar, menu por clique direito, seleção de saída e atalho individual com proteção contra conflitos.

### 4. Itens preservados da R21W

- TRILHA como parada da programação com horário previsto de chegada, esperando comando do operador para continuar.
- PAUSA manual, contadores, horário previsto por item na Playlist (entrada à esquerda / duração à direita), cartões e cores.
- Centralização automática, seis históricos, marcadores e regras MIX da GRADE, proteção do áudio NO AR e histórico, Delete somente em itens futuros, FIXO, saídas e Mixer.

## Compilação local

1. Extraia este ZIP **em uma pasta nova**. Não sobreponha à pasta da R21W.
2. Abra `CATARINA_R21X_COMPLETA`.
3. Execute `COMPILAR_E_ABRIR_R21X.bat` com o MSYS2/Qt 6 já instalado.
4. Se falhar, encaminhe `COMPILACAO_WINDOWS_LOG.txt` desta versão.
5. **Primeiro teste com a saída AR isolada da transmissão.** Valide os itens de `TESTAR_R21X_WINDOWS.md`.

Os testes do núcleo C++ rodaram no ambiente de preparação: **50/50 aprovados**.
A interface Qt 6 não foi compilada aqui (dependências Qt 6 de desenvolvimento indisponíveis). Não considerar homologado o funcionamento gráfico ou a operação em transmissão até o teste no Windows.
