# Catarina — Central de Produção TTS (desenvolvimento isolado)

## Proteção da V41 em teste

**NÃO MODIFICAR a grade**, seus métodos de edição, rolagem, centralização,
previsão, visual nem execução. Este módulo está em `tts-center/**`.
**EXE experimental autorizado pelo responsável** (12/11/2026); não publicar, instalar nem substituir a V41 atual automaticamente.

Esta entrega contém **domínio, testes e interfaces WPF isoladas** de
administração e acervo. Ainda não há ligação com o histórico real do
AR nem chamadas à API. A janela **não está ligada** à V41 instalada.
`TtsCommandStore`, `TtsStudioWindow`, leitor TXT, `OperatorPlanJournalV2`
e player da V41 **não foram modificados**. Não apresentar os comandos
como executáveis no programa atual antes de terminar a integração.

## Áreas do futuro painel

1. **Locutores** — nome de apresentação, fornecedor (Google/ElevenLabs/
   OpenAI), voz e modelo, estilo/identidade, sotaque e pré-escuta. O mesmo
   locutor pode participar de vários programas.
2. **Programas** — programa, dia/horário habitual, locutor padrão, quadros,
   blocos, identidade e regras editoriais.
3. **Prompts e textos de exemplo** — por abertura, música, intervalo, retorno,
   previsão, horóscopo, notícia, hora certa, curiosidade, abraço, encerramento,
   drops etc. Cada modelo guarda separadamente:
   - objetivo/instruções para redigir texto;
   - exemplo de estilo **não reproduzido literalmente**;
   - instruções para interpretação vocal (TTS);
   - dados dinâmicos necessários e modo fixo, variável ou gerado;
   - execução manual, programada ou ambas.
4. **Acervo operacional** — modelos aprovados visíveis ao operador, código
   `@TTS_...`, busca, arrastar ou inserir antes/depois do item selecionado,
   pré-geração, botão gerar agora e pré-escuta. Modo administração exige
   autenticação de editor; operadores não alteram os prompts.
5. **Histórico e monitoramento** — lista do que foi solicitado, gerado,
   reutilizado por cache, inserido, tocado, erro/API, além de cópia do roteiro
   e duração de cada áudio real.

Os controles WPF de cadastro e acervo já foram criados e compilados como DLL.
O `TtsCenterAdminWindow` aceita uma política de permissão do aplicativo
e **por padrão é somente leitura**. O login/autenticação real do
administrador ainda precisa ser integrado. O acervo pesquisa e emite pedidos
de inserção, mas a grade atual ainda não recebe esses eventos.

## Top 10 — Júlia Matos — edição diária por volta das 18h

Músicas previstas sempre do **10º lugar ao 1º**. A edição deve conter um
`RunId` único, dez identificadores reais de áudio na fila, posição, título
e artista. O **ranking é editorial**: não pode ser deduzido da hora nem da
posição visual de um cartão da grade.

Comandos de propósito fixo (exemplos, após integração):

| Código | Quando roda | Dados permitidos |
| --- | --- | --- |
| `@TTS_TOP10_ABERTURA` | Início | Identidade do Top 10 e apresentação da edição |
| `@TTS_TOP10_POSICAO` | Antes da música seguinte | Posição + título + artista **conferidos com o próximo item real da fila do AR** |
| `@TTS_TOP10_DESANUNCIO` | Após música/bloco | Apenas músicas **confirmadas como executadas**; resumo de toda edição ou desde o último intervalo |
| `@TTS_TOP10_INTERVALO` | Saída para comerciais | Fala de passagem sem posição imaginada |
| `@TTS_TOP10_VOLTA` | Volta do intervalo | Retomada, com posição só se houver confirmação |
| `@TTS_TOP10_ENCERRAMENTO` | Após a 1ª colocada | Encerrar somente quando as dez músicas tiverem sido realmente tocadas |

Uma edição pode usar o mesmo comando `@TTS_TOP10_POSICAO` várias vezes,
porque posição, artista e música variam **conforme o estado confirmado do
AR no momento daquela fala**. Portanto a voz não deve depender de inserir
manualmente dez prompts diferentes nem supor que um item previsto já tocou.

### Fluxo de informação sem alteração do motor

```text
Pauta Top 10 (posições oficiais e IDs da fila)
          +             +          +
Histórico REAL do AR    |      Próximo item REAL do AR
          |             |          |
          +----------> Adapter SOMENTE LEITURA
                            |
                  Validação de consistência
                            |
                Prompt editorial com exemplos
                            |
                Redação do texto com fatos
                            |
                   Síntese de voz TTS
                            |
              Cache por edição+conteúdo+voz
                            |
              Locução pronta com metadados
                            |
             Comando manual ou programado
                    na fila atual
```

Se ocorrer remoção/adição/troca de músicas, falha de medição,
interrupção ou falta de conexão com o AR, o sistema precisa **bloquear
anúncios com informações inconsistentes**. Nunca dizer que tocou uma
música com base em horário estimado. Ao reiniciar o Estúdio, a identidade
da edição e seu diário de execução precisam ser recuperáveis do registro
persistente, não apenas de uma lista curta em RAM. O journal de execução
**ainda precisa ser integrado**.

### Geração antecipada

- Abertura fixa/recorrente pode ser preparada cedo, com data e edição corretas.
- Antes de cada música, o texto pode ser preparado quando o **próximo item do
  AR estiver confirmado**, nunca somente por posição programada.
- Desanúncio e recap só podem ser finalizados após confirmação da execução.
- Mudança de locutor, instrução, texto, data, versão ou fatos musicais invalida
  a pré-geração anterior.
- Em caso de API indisponível, emitir alerta e não passar texto com fatos
  falsos; evitar deixar o AR esperando uma requisição de voz.
- Dados dinâmicos de jornalismo/previsão do tempo exigem fontes atuais
  verificadas, com registro de atualização. Não simular previsão ou notícia.

## Implementação atual — código isolado, SEM EXE

- `src/Catarina.TtsCenter/Models.cs`: locutores favoritos, programas,
  tipos de fala, instruções para redação, textos-exemplo, instruções de
  voz, modos manual/programado e códigos persistentes `@TTS_...`.
- `src/Catarina.TtsCenter/TtsCatalogueRepository.cs`: gravação segura
  e atômica, backup, verificação de versão e autorização externa de editor.
  Configurações novas ficam isoladas em
  `%LOCALAPPDATA%/CatarinaNative/TtsCenter/catalogue-v1.json`.
- `src/Catarina.TtsCenter/TtsProductionPlanner.cs`: prepara pedidos
  de locução para uso manual ou agendado, distingue texto fixo/variável/
  gerado, bloqueia falta de contexto, evita cache incorreto por mudança
  de fala/voz/edição, atribui nome do locutor, tipo, programa e duração
  **somente depois de medição real do arquivo gerado**.
- `src/Catarina.TtsCenter/TopTenCueComposer.cs`: Top 10 10→1 e fatos
  musicais verificados; impede anúncio de música pulada ou não tocada.
- `src/Catarina.TtsCenter/TopTenLiveCueBridge.cs`: contrato de acesso
  **somente leitura** ao AR; rejeita snapshot antigo, incompleto ou
  puramente estimado; reconhece a categoria nativa `Música` e os IDs
  GUID de ocorrências do Catarina.
- `src/Catarina.TtsCenter/TopTenPlaybackJournal.cs`: diário local
  independente por edição, com gravação atômica, recuperação após
  reinício e aceitação de crossfade. **Só será alimentado quando o
  adaptador real de fim natural de reprodução estiver pronto.**
- `src/Catarina.TtsCenter.Wpf/TtsCenterAdminWindow.xaml`: central visual
  moderna, cartões e editor de locutores/programas/prompts, sem tabelas;
  edição exige autorização real do aplicativo.
- `src/Catarina.TtsCenter.Wpf/TtsAcervoControl.xaml`: atalhos por
  programa/locutor, busca, evento de solicitação de inserção e arrastar
  com formato de dados próprio (não confundível com caminho de áudio).
- `tests/Catarina.TtsCenter.Acceptance`: testes em Windows do
  Top 10, salvamento concorrente, cache, duração, histórico, reinícios,
  crossfade, validação de fila, corrupção e bloqueios de segurança.

### Descobertas no código original e integração obrigatória

- `QueueEntry.Id` já é um GUID em forma de texto (formato `N`),
  diferente do nome de arquivo; é um ponto de partida para identidade.
- `QueueEntry.Kind` usa `Música` com acento (não `MUSIC`).
- A lista `_playedHistory` / `RecentPlaybackHistory` contém faixas que
  **saíram do ar mesmo quando avançadas ou paradas**. Portanto ela
  **NÃO comprova que a música foi concluída**. O Top 10 exige um
  evento confirmado de término natural do AR e deve bloquear a
  locução quando essa prova não estiver disponível.
- `TtsCommandStore` usa `%LOCALAPPDATA%/CatarinaNative/tts-commands.json`;
  o novo catálogo NÃO é automaticamente registrado nele.
- O cache legado de `PrepareCodesAsync` identifica o modelo gravado,
  mas pode ignorar mudanças de valores dinâmicos após a resolução. É
  necessário integrar a identidade **da fala resolvida** para evitar
  reproduzir notícia/música antiga no Top 10.

**Ainda por implementar:** conexão de autenticação, chamada de geração
de texto/voz, medir arquivos com o motor de áudio, registrar os eventos
reais do AR, incluir os atalhos na busca e na grade e integrar o código
com o TTS já existente. O aplicativo V41 original permanece intacto e
não foram publicados executáveis desta linha de desenvolvimento.

### Teste isolado de código (sem EXE do Catarina)

```powershell
dotnet run --project tts-center/tests/Catarina.TtsCenter.Acceptance/Catarina.TtsCenter.Acceptance.csproj -c Release
```


## Integração TTS no Studio — etapa de novembro/2026

A compilação de integração **V41 + Centro TTS** foi validada em um
espelho temporário da fonte aprovada. A versão que o operador está
testando continua intacta.

- `integration/StudioPilot/apply_tts_center_pilot.py` aplica alterações
  **somente ao espelho de laboratório**. O script confere hashes dos
  arquivos originais e recusa qualquer mudança no XAML principal,
  `MainWindow.xaml.cs`, motor do AR, journal V2, serviço TTS e ETA.
- `MainWindow.TtsCenterPilot.cs` adiciona os botões do novo acervo e
  da central na área **LOCUTOR INTELIGENTE / TTS**. Acesso ao cadastro
  exige senha de administração; o operador usa o acervo sem esse privilégio.
- `TtsCenterOperatorWindow.xaml` oferece os prompts já aprovados; as
  falas **fixas** abrem com o texto cadastrado. Nas falas dinâmicas,
  o operador precisa informar o **texto final conferido**.
- `TtsStudioWindow.TtsCenterPilot.cs` preenche a janela **original**
  de geração Google/OpenAI/ElevenLabs com voz, modelo, instrução e
  texto preparado. Não gera nem insere automaticamente; o operador
  continua usando os botões nativos GERAR VOZ e ADICIONAR À GRADE.
- `TtsAdminAccessStore.cs` armazena somente hash/salt da senha local,
  com PBKDF2-SHA256. No primeiro uso, o responsável cadastra a senha,
  e nos próximos usos o editor exige autenticação. **Não é segurança
  contra alguém com acesso completo ao mesmo perfil Windows:** para
  políticas fortes, usar contas Windows separadas e permissões no SO.
- A administração possui um botão **Ativar TTS fixo no TXT**. Só
  permite um prompt `FixedText` sem variáveis nem dependência de
  dados atuais. O adaptador confere e faz backup de
  `%LOCALAPPDATA%/CatarinaNative/tts-commands.json` antes de salvar
  usando o mecanismo nativo `TtsCommandStore`.
- Após a publicação de um comando fixo, o operador pode programá-lo
  nos TXT por seu código `@TTS_...`. Essa **publicação não edita os
  TXT nem insere itens na grade**; ela disponibiliza um comando para
  a automação de voz existente.
- Comandos que dependem de música, previsão, notícia, hora, horóscopo
  ou texto novo **NÃO são publicados como fala fixa**. Precisam de
  preparação por edição e dados confiáveis antes de integrar a
  geração automática.

**Teste automatizado:** `validate-tts-center.yml` no Windows faz
`dotnet build` do domínio, WPF e V41 integrado em modo sem apphost
(`-p:UseAppHost=false`). O workflow exige que nenhum `.exe` tenha
sido criado, e roda os testes de regras, cache, credenciais, Top 10
e recuperação de histórico. Um resultado verde comprova apenas
**compilação e testes automatizados**, não execução da UI no ar.

### Pendências para homologação

1. Testar manualmente as janelas Windows e o encaixe nos paineis
   existentes, com grade off-air.
2. Medição e persistência da duração real de cada áudio TTS gerado;
   cartões do AR com locutor e contexto da locução completos.
3. Alimentar a fonte de dados AR de **eventos confiáveis de conclusão
   natural**, distinguindo música interrompida ou avançada. O histórico
   visual `_playedHistory` não basta.
4. Engrenar roteiro dinâmico (texto novo por edição) com
   pesquisa/previsão/noticiário verificados, pré-geração,
   custos/limites de API e cache do texto realmente resolvido.
5. Validar inserção manual e agendamento de comandos dinâmicos no
   motor existente sem modificar a playlist aprovada.
6. Executáveis experimentais agora estão autorizados, mas somente
   para **testes off-air**, com versão separada e V41 preservada.


## Identificação TTS obrigatória nos cartões da grade (solicitado em 12/11/2026)

Para cada **ocorrência** TTS da grade, e não apenas para o código
`@TTS_...`, mostrar informação distinta dos áudios convencionais:

- Fundo/contorno dedicado à **LOCUÇÃO TTS**.
- **Azul pulsante** com símbolo de geração quando o áudio estiver sendo
  criado; sem esconder os comandos normais do cartão.
- **Verde**, símbolo ✓ e duração real somente depois de confirmar um
  arquivo gerado válido; áudio recuperado do cache também identificado.
- **Amarelo** para esperando dados reais ou horário de pré-geração.
- **Vermelho** para falha da API, áudio ausente, ou geração não verificável.
- Campos separados: programa, tipo/nome da fala, locutor identificado,
  código TTS, estado e duração depois de medida.
- **Área de altura própria** na parte inferior do cartão, em linha(s) do
  layout, com `TextWrapping` e sem `Canvas`, `Absolute` ou controles
  sobrepostos. A altura deve se adaptar às informações.
- **V41 intacta no núcleo**: jamais alterar a lógica da grade, ordem,
  editor, player, centralização automática, prioridades ou tempo de áudio.
- Status deve ser **por identidade da ocorrência e assinatura da edição**.
  Não apresentar como pronto um segundo uso de `@TTS_...` apenas
  porque outro uso foi gerado anteriormente.

Implementação inicial concluída em código isolado:
`TtsGradeCardPresenter.cs` determina a apresentação e confere
a identidade exata, existência do arquivo e duração.
`TtsGradeCardIndicator.xaml[.cs]` fornece uma faixa WPF com 3 linhas
Auto e espaço reservado, cor por status e pulsação visual suave apenas
enquanto o texto/voz são gerados. Testes em
`TtsGradeCardTests.cs` verificam os casos de arquivo ausente,
status divergente, áudio pronto, geração e falha.

**Ainda pendente:** vincular `TtsGradeCardIndicator` à
`OperationalScheduleGrid` **com correspondência exata do item
e do job**, respeitando a virtualização/reutilização dos cartões
e validando no Windows que não alterou a rolagem/centralização.
A nova faixa não pode aparecer errada no cartão de música ou
de outra execução, nem provocar troca da ordem dos cartões.

**Autorização EXE atualizada**: o responsável autorizou a partir desta
etapa gerar futuros EXEs de teste quando estiverem prontos,
**sem nova pergunta**. Manter builds de teste isolados, nunca
substituir a V41 estável automaticamente.


## Biblioteca de trilhas de fundo — geral e por programa

**Pasta geral** é cadastrada na área protegida **Trilhas gerais**,
com seletor de pasta do Windows e volume padrão. Cada programa possui
seus controles em **Programas**:

- **Origem:** desligada (`Off`), somente a **pasta geral**, somente a
  **pasta do programa** ou **preferir programa e recorrer à geral**
  quando a pasta exclusiva não tem arquivos válidos
- **Escolha:** trilha MP3/WAV específica (`Fixed`), rodízio em ordem
  (`Rotate`) ou sorteio sem repetição imediata
  (`ShuffleNoRepeat`)
- **Repetir em loop** durante cada locução, com **volume próprio**
  (0–100%) ou `-1` para herdar o volume geral
- **Fade de entrada e saída** configuráveis, para que o fim da locução
  não deixe uma trilha tocando sozinha
- **Identificação por programa**, para que Top 10, Acorda Catarina,
  notícias etc. não compartilhem indevidamente o rodízio

Implementado em `TtsBackgroundTrackPlanner.cs` e
`TtsBackgroundRotationStore.cs`. O primeiro retorna um
**plano de reprodução de trilha**, sem reproduzir o áudio; o segundo
salva a última trilha por programa em JSON atômico, separado dos
TXT, do journal da playlist e do acervo musical. A seleção não
sorteia outro arquivo quando a trilha **fixa** está ausente — avisa
o operador. Pastas ausentes e vazias não bloqueiam a reprodução
do AR. Seleção aceita arquivos MP3/WAV da pasta selecionada.

Os testes `TtsBackgroundTrackTests.cs` cobrem pasta exclusiva,
fallback geral, escolha fixa, rodízio/sorteio, volume herdado,
reabertura do programa e proteção contra histórico corrompido.

**Integração ainda pendente:** ligar o plano ao mixer
de TTS para a trilha realmente iniciar junto da fala, repetir
enquanto necessário, respeitar o volume configurado, encerrar
junto da fala e deixar o AR principal intacto. O código
atual de seleção **não toca nem mistura áudio**, e não altera
a grade da V41.


## Diálogos assistidos — apresentador AO VIVO e convidado TTS

**Requisito confirmado:** diálogo não é disparado automaticamente. O
locutor ao vivo lê a chamada, confere a resposta gravada na mesma tela,
pressiona **PLAY MANUAL** na hora desejada e, após a conclusão da
resposta, lê o texto de devolução. Nenhum timer pressiona PLAY.

A nova janela experimental `TtsDialogueWindow` inclui:
- **Parte 1 — Ao vivo:** chamada do Luiz, editável e exibida no roteiro;
- **Parte 2 — Resposta TTS:** texto final do Carlos/Júlia/repórter
  editável, botão GERAR RESPOSTA (API do provedor) ou importar WAV/MP3
  pronto, estado da geração, botão PLAY apenas se o áudio existir;
- **Parte 3 — Ao vivo:** devolução ao Luiz, marcada LIDA manualmente;
- Fonte/roteiro confirmado obrigatório para notícia/previsão e outras
  falas dependentes de fatos. Exemplos são referências e **não serão
  transformados automaticamente em notícias ou previsão**;
- Proteções: não tocar antes de pronto, não repetir com clique duplo,
  não confundir edições, não marcar concluído antes de terminar,
  invalidar o áudio se texto ou fonte mudar.

Modelos iniciais para **Bom Dia 87**:
**previsão do tempo com Carlos Souza**, **horóscopo com Júlia Matos** e
**boletim de repórter convidado**. A geração TTS se conecta ao gateway
já usado pelo Estúdio, porém somente quando acionada manualmente
pelo operador. Para iniciar sem custos da API, é possível carregar
arquivo de áudio já existente e confirmar sua correspondência ao texto.

**LIMITAÇÃO IMPORTANTE DO TESTE:** o botão PLAY desta nova janela
reproduz na **saída padrão do Windows** para ensaio OFF-AIR,
ainda **não** na saída AR. Essa conexão exige fase adicional de
roteamento à placa e tratamento de interrupções. Não usar como
transmissão e não concluir que a resposta será enviada ao ar.

### Gerar pacote portátil de teste Windows (com autorização)

O GitHub Actions ganhou `build-tts-center-windows-test.yml`: valida
os testes, monta a fonte V41 aprovada em diretório temporário, aplica
somente a sobreposição TTS e faz `dotnet publish` Windows x64. Quando
a execução estiver verde, oferece o artefato
`CATARINA_V41_TTS_DIALOGO_TESTE_WIN64` para baixar pelo GitHub Actions.

**Fallback local em Windows 11**, se o GitHub Actions não puder iniciar:
na cópia completa do repositório com a fonte V41 e os scripts, execute
`tts-center/integration/StudioPilot/CRIAR-EXE-TESTE.cmd`. Requer
**.NET SDK 10** e **Python 3**; faz SHA256 do ZIP original, roda
os testes e, se tudo passar, cria na raiz do projeto o ZIP portátil
`Catarina_V41_TTS_Dialogo_TESTE_WIN64_yyyymmdd-hhmmss.zip`.
A versão oficial da rádio não é substituída.

**Precaução:** testar em outro computador ou conta Windows separada,
porque a fonte V41 usa o armazenamento de perfil
`%LOCALAPPDATA%/CatarinaNative`; executar versões distintas
no perfil de produção pode sobrescrever seus arquivos de estado.
O pacote contém `LEIA-ANTES-DO-TESTE.txt`.


## Credenciais OpenAI / Google protegidas no Windows (13/11/2026)

**O operador não informa chaves na tela de diálogo.** O botão
`⚙ CONFIGURAR CHAVES IA · OPENAI / GOOGLE` na Central TTS abre
uma janela administrativa separada (com autorização de administrador
já existente).

- **OpenAI:** gera os textos de rádio. A janela solicita a chave somente
  ao salvar/substituir, e exibe depois apenas *cadastrada/não cadastrada*.
- **Google AI Studio:** converte o roteiro final aprovado em áudio TTS.
  A mesma regra de ocultar a chave se aplica.
- As chaves persistem no **Gerenciador de Credenciais do Windows**,
  como credenciais genéricas com nomes próprios da Central TTS, no
  contexto do usuário Windows. **Não são gravadas** no arquivo JSON
  de prompts, no TXT GRADE/MAPA ou na pasta de áudio.
- Para apagar, use `Remover chave` na mesma janela. Não expomos
  a chave para copiar ou visualizar. Outro perfil/computador
  exige novo cadastro.
- Chaves de API são diferentes de assinaturas ChatGPT/AI Studio e
  podem gerar custos por requisição.

### Novo diálogo (laboratório OFF-AIR)

Fluxo simples:
1. Selecione **Previsão do tempo**, **Horóscopo** ou **Repórter**.
2. **PREPARAR TEXTO + VOZ** chama OpenAI Responses API, usa
   `web_search` para quadros atuais, mostra o texto e as fontes
   clicáveis e, em seguida, prepara Google TTS.
   Alternativamente pode gerar só o texto, revisar e pedir só a voz.
3. O locutor ao vivo lê a chamada; aperta **PLAY MANUAL** somente
   quando desejar ouvir a resposta. A devolução segue na mesma tela.
4. A reprodução continua **somente para teste na saída padrão do
   Windows, não integrada ao AR**. Não usar no ar até homologação.

Para **previsão**, a OpenAI recebe pedido explícito sobre
**São João do Sul e Extremo Sul de Santa Catarina** e exige
fontes identificáveis. Nenhuma previsão é dada como pronta
sem pesquisa web concluída com fontes. O locutor ainda deve
revisar o texto antes da transmissão. Notícias específicas
podem receber assunto ou link adicional. Se informação atual
não for encontrada, o sistema impede a preparação da voz.

`TtsProviderCredentialVault.cs`: Windows Credential Manager;
`TtsProviderSettingsWindow.xaml[.cs]`: cadastro protegido;
`TtsOpenAiTextService.cs`: texto via API OpenAI, fontes online;
`TtsDialogueWindow.xaml[.cs]`: operação/edição e PLAY manual.

**Atenção:** essas alterações exigem novo build experimental no Windows
para serem testadas. Após a revisão do código, a compilação completa
e o uso com chaves reais precisam ser testados antes de declarar
a integração pronta.

## Escala por programa — Acorda Catarina 05h–08h

Exemplo cadastrado para o **Acorda Catarina**: locutor Google TTS
**Carlos Souza**, janela **05:00 inclusive a 08:00 exclusive** (horário
local da emissora), sem assumir o locutor de outros programas.
A janela pode ser alterada na administração, em `Programas`.

Código de hora certa específico: `@TTS_AC_HORA`. O sistema mantém
a receita **desativada por padrão** até configurar e homologar a
integração com a grade. O planejador `TtsOnAirClockPlanner`
calcula a frase a partir do **relógio real no momento do chamado**,
escrevendo horas e minutos por extenso para o Google TTS.
O texto não usa a hora do TXT nem a previsão estimada da playlist.

Um cue de hora certa expira na mudança de minuto. Antes de enviar um
áudio ao AR será obrigatório validar novamente hora, janela de
programa, código, locutor e edição; se não bater, bloquear/descartar o
áudio velho em vez de anunciar o horário errado. Esse mecanismo de
planejamento e testes não significa que o **motor de AR** já esteja
conectado ao relógio: a conexão e o teste Windows ainda faltam.

Por exemplo: Carlos pode falar a hora certa em 06:12, mas um áudio
rotulado 06:12 não fica elegível para tocar às 06:13. Às 08:00 o
código do Acorda não pode entrar como se o programa ainda estivesse
no ar.

O registro `TtsProgramAirtime` faz parte do catálogo de programas,
e a Central de Produção permite editar início/fim da escala. Outras
vozes, blocos, notícias, horóscopo e chamadas musicais continuam
independentes por programa e por código.

## Central de Operações visual — laboratório

Tela inicial única `TtsOperationsCenterWindow.xaml`, acessível por
**✦ CENTRAL DE OPERAÇÕES · TTS** no estúdio de testes. Ela apresenta,
sem poluir a grade, um resumo dos quadros cadastrados, quantos estão
habilitados, filtro por programa, busca por código, locutor e tipo de
produção. No painel lateral, detalhes do quadro selecionado.

Os botões dão acesso a **Produzir agora**, **Produzir diálogo**,
**Painel do locutor**, **Acompanhamento**, **Programas/vozes/rotinas** e
**Chaves de IA**. O botão **Atualizar** recarrega o catálogo salvo,
sem necessidade de reiniciar o software.

**Importante:** os estados `CONFIGURADO`, `DINÂMICO` e
`DESATIVADO` significam *cadastro*, não áudio efetivamente gerado
ou liberado para o ar. O painel nunca marca um roteiro como pronto
sem mídia validada; a conexão com o AR e a geração diária autônoma
ainda estão em desenvolvimento. Isso é intencional para impedir
falsa prontidão no estúdio.

Essa mudança substitui os múltiplos botões de piloto da barra
principal por um só ponto de entrada. A V41 estável, sua grade,
reprodução, TXT e saídas de áudio não foram modificadas.

### Atualizar a cópia experimental no Windows

Colocar `ATUALIZAR-CENTRAL-IA.cmd` na pasta
`tts-center/integration/StudioPilot` e executar. O atualizador
busca os arquivos de UI e a integração correspondente, com backup
das versões anteriores. Em seguida executar
`CRIAR-EXE-TESTE.cmd` para verificar compilação/testes e gerar
novo ZIP experimental.

O build, o uso com chaves reais e a saída de áudio devem ser
validados no Windows antes de usar no ar.

## Preparação automática a partir da playlist REAL (13/11/2026)

Objetivo operacional definido pelo locutor:

- Arrastar um **código TTS** para qualquer posição permitida da grade.
- O cartão do código entra como **PROGRAMADO**, sem tentar gerar voz imediatamente.
- Quando a **ETA de execução real** do cartão se aproximar, um *worker*
  isolado prepara **OpenAI (texto)** e **Google (voz)**; nunca é o thread AR
  que aguarda a API. A configuração **5 ou 10 minutos** significa a meta
  de **áudio pronto** nessa antecedência, NÃO o início da geração. Para
  locuções comuns há margem inicial de 3 minutos: cartão previsto para
  07h25 com meta PRONTO ÀS 07h20 começa a tentar gerar às **07h17**.
  Trata-se de meta, não garantia caso as APIs/Internet falhem.
  Se mover o cartão para 09h, recalcula a janela.
- Se áudio válido já estiver pronto e ainda corresponder à edição e
  ao item da playlist, não repete a cobrança de geração.
- Se o cartão for removido, desaparecer da playlist ou pertencer à
  outra edição, não encaminha áudio antigo. O AR não pode parar se
  a API falhar; status **FALHA/AUSENTE**, com política de pular ou
  substituir a chamada depois de homologação.
- Comandos **HORA CERTA** não podem ser convertidos cinco minutos antes
  com frase fixa: precisam do minuto real e validar novamente antes do
  disparo. Dependendo da latência da voz TTS, será necessário cache
  de candidatos/trechos ou outra estratégia homologada para resposta
  instantânea.
- **TEMPERATURA AGORA** abre preparação perto de **3 minutos antes**
  da execução prevista, desde que a fonte informe data/hora da medição.
  Dados com mais de **5 minutos** no momento do disparo são considerados
  antigos e exigem atualização ou omissão. Não inventar valores. Este
  quadro não pode prometer ficar pronto 10 minutos antes e continuar
  afirmando que a temperatura é a de "agora".
- **MÚSICA TOCANDO AGORA** aguarda confirmação do ID real do arquivo
  no motor AR; não pode confiar apenas no nome da próxima música no TXT.
- O operador pode, além disso, gerar manualmente qualquer texto que
  fornecer, ouvir e depois inserir o áudio na grade sem criar rotina
  recorrente.

Arquivos de regra e orquestração independentes da grade:
`TtsPlaylistPreparationPlanner.cs` e
`TtsPlaylistAutoPreparationCoordinator.cs`.
Eles controlam elegibilidade, ETA, fontes e chamadas ao
`TtsPreGenerationService` injetado, inclusive evitando duplicação.
Testes: `TtsPlaylistPreparationTests.cs` e
`TtsPlaylistAutoPreparationTests.cs`.

**Estado atual: regras e testes de domínio no GitHub, NÃO integração
funcional ao AR do Catarina.** Ainda precisam ser implementados e
homologados o drag/drop real do cartão TTS, o evento de ETA na
grade nativa, o adapter de pesquisa OpenAI, a voz Google no
worker real e a conexão da mídia pronta com o playback/preview.
A abertura ou atualização da Central, sozinha, não inicia esses
processos. Não prometer funcionamento no ar antes do teste Windows.

## Produção editorial por edição e por bloco

O cadastro de **programa, locutor, prompt e código** é reaproveitável, mas
cada ocorrência da programação recebe uma identidade de edição própria:
`ProgramRunId + BlockId + Code`. Alterar a posição prevista (ETA) não
cria outra chamada de IA; um novo bloco ou edição recebe outra identidade.

A estrutura `TtsEditorialEditionWorkflow.cs` permite três saídas para
o **mesmo comando**, escolhidas por edição:

1. **Texto para locutor ao vivo** (`LivePresenterText`): OpenAI prepara
   o roteiro, o operador revisa/aprova e então ele fica disponível no
   teleprompter. Não é feito nenhum pedido de geração de voz.
2. **Texto aprovado e voz** (`ReviewThenVoice`): texto gerado, editável
   e aprovado antes de pedir áudio ao Google (ou ao provedor TTS associado).
   Se o texto muda, a aprovação e o áudio anterior ficam inválidos.
3. **Voz totalmente automática** (`AutomaticVoice`): o comando da grade
   recebe dados confirmados do adaptador, gera um novo roteiro e solicita
   a voz sem apresentar uma caixa de edição ao locutor. Informações ainda
   não verificadas bloqueiam essa autorização.

O lote `TtsProgrammeBatchPlanner.Build` pode montar **todas as falas
de um programa** de uma única vez, preservando a identidade de cada
bloco. Uma mesma rotina pode aparecer em vários blocos com textos
diferentes. Conteúdos realmente dinâmicos (**hora certa**, música atual,
próxima faixa confirmada e temperatura atual) permanecem em
`WaitingForLiveFacts` até receber informações contemporâneas à
execução. Eles não são sintetizados antecipadamente como se fossem
dados estáticos.

A lista `TtsScriptVariables.Available` fornece dicas para o editor:
`{{RADIO}}`, `{{PROGRAMA}}`, `{{DATA}}`, `{{DIA_SEMANA}}`,
`{{PERIODO}}`, `{{HORA}}`, `{{MUSICA_ANTERIOR}}`,
`{{MUSICA_ATUAL}}`, `{{PROXIMA_MUSICA}}`, `{{ARTISTA}}`,
`{{TEMPERATURA}}`, `{{SENSACAO}}` e `{{TEMPO_AGORA}}`.
A tela administrativa passa a oferecer um painel recolhível com essas
variáveis, mas a resolução dos valores reais deve ser feita pelos
adaptadores de relógio, meteorologia e grade, sem inventar informação.

**Limite atual:** esse código representa a lógica editorial e os
testes de aceitação, **não a conexão definitiva de arrastar/soltar,
teleprompter, geração em lote ou disparo no AR**. As telas de produção
e de operação ainda precisam chamar essas interfaces, persistir os
estados e executar testes reais no Windows. Não declarar o fluxo pronto
para transmissão apenas porque o modelo e seus testes foram adicionados.

## Editor visual de programas e roteiro ao vivo — em teste

O botão principal `PRODUÇÃO · TEXTO E VOZ` abre
`TtsProgrammeProductionWindow`, independente do motor de reprodução
V41. A janela oferece:

- Escolha do programa, locutor/código e identificador da edição;
- Inclusão individual de falas, ou **PROGRAMA INTEIRO** para carregar
  todas as falas cadastradas daquele programa;
- Modos **Somente texto · locutor ao vivo** e
  **Revisar texto e depois gerar voz**;
- Geração pela OpenAI via `TtsOpenAiProgrammeTextService`, com busca
  web e exigência de fontes identificadas para notícias/previsões;
- Texto editável e aprovação explícita antes de solicitar o Google TTS;
- Geração sequencial de vários textos e, depois da aprovação, várias
  vozes Google, com status independente por bloco;
- Pré-escuta **na saída padrão do Windows, fora do AR**; pode-se abrir
  o roteiro aprovado no Estúdio TTS nativo;
- Superfície de arraste de áudio real via formato Windows `FileDrop`.
  **Ainda é necessário homologar o alvo de soltura da playlist nativa**;
- **ABRIR EDIÇÃO SALVA** para recuperar textos, notas, aprovações e
  referências a áudios já produzidos, sem fazer novas chamadas API;
- **ABRIR ROTEIRO AO VIVO** para o apresentador ler texto aprovado em
  letras grandes. O roteiro é revalidado periodicamente e deixa de
  ser exibido como aprovado se o texto for editado.

Cada ocorrência do mesmo comando recebe identidade de bloco própria;
a edição de um texto cancela o estado de áudio pronto só desse bloco.
O texto aprovado tem SHA-256 e a integridade do arquivo de áudio é
reverificada ao reabrir. O sistema não mostra PRONTO se a mídia sumiu
ou mudou. Chaves OpenAI/Google permanecem no Gerenciador de Credenciais,
não nos roteiros.

As variáveis estáticas `{{RADIO}}`, `{{PROGRAMA}}`, `{{DATA}}` e
`{{DIA_SEMANA}}` podem ser resolvidas localmente, sem gastos de IA.
Já `{{HORA}}`, `{{TEMPERATURA}}`, `{{SENSACAO}}` e músicas ligadas
à execução real NÃO são resolvidas no editor antecipadamente.
Esses blocos aguardam o adaptador de dados dinâmicos do AR.

**Limites que ainda precisam de teste/implementação:** o formato
`FileDrop` precisa de aceitação no destino de grade do Estúdio; o
mecanismo recorrente que cria uma nova fala por bloco na execução real
ainda não está conectado ao motor nativo; a trilha de fundo por programa
ainda não foi misturada nesse caminho de produção em lote; e a
compilação/executável Windows desta revisão não foi homologada. A
versão estável da V41 e o XAML da grade não foram modificados.

## Integração experimental: acervo → grade nativa → pré-geração

Este piloto **não altera MainWindow.xaml, o motor AR nem o fluxo legado de
edição da V41**. Instala dois handlers WPF no `PreviewDragOver` e
`PreviewDrop` da própria `OperationalScheduleGrid`. Isso permite
reconhecer `Catarina.TtsCenter.Command.V1` sem deixar o handler de
áudio legado consumir o comando como caminho de MP3.

- **Na Central**: `ACERVO · COMANDOS TTS` abre a janela de códigos.
  Atalhos manuais continuam na produção; só rotinas `PlaylistCode`
  habilitadas aparecem como elegíveis para arrastar.
- **No cadastro**: salvar uma receita de texto FIXO, habilitada e com
  locutor Google ativo, sincroniza o **mesmo código**, texto e voz com
  o cadastro nativo, usando cópia de segurança e verificação já existentes.
  Neste teste de operador único não há senha adicional; as credenciais
  Google/OpenAI continuam no Gerenciador de Credenciais do Windows.
- **No bloco futuro da GRADE**: o drop valida receita, arquivo de
  cadastro e chave Google; insere o código na posição do mouse
  usando `FutureAudioPinPolicy.Current` +
  `TryCommitFutureCodes` (diário transacional aprovado).
  Mantém os MP3 fixados de vizinhos e nunca escreve no TXT oficial.
- **Na fila já carregada**: um código sem áudio validado é recusado.
  Áudios já produzidos podem ser arrastados como arquivos MP3/WAV pelo
  mecanismo nativo existente. O piloto não coloca item vazio no AR.
- **Preparo antecipado de texto fixo**: um timer leve acompanha a
  **ETA real publicada pela PlaylistV2**. `PreGenerationMinutes`
  significa *pronto até T−5 ou T−10*, e o início começa até 3 minutos
  antes dessa meta (T−8/T−13), em melhor esforço.
  A síntese usa a API protegida Google + cache original do
  `TtsCommandStore`, fora da thread de UI/AR, com uma tarefa de
  cada vez, verificação da mídia e status no monitor TTS.
- **Dados dinâmicos**: hora certa, clima atual, música tocando
  e próxima música não são pré-gerados como texto fixo e ainda não
  são aceitos como áudio na grade. A política
  `TtsDynamicDispatchPolicy` implementa rejeição de minuto vencido,
  medição meteorológica antiga e mudança da música/ordem antes de tocar,
  mas **ainda precisa de um adaptador de dados reais e de execução no AR**.

### Teste de aceitação no Windows — ainda obrigatório

1. Trabalhar na pasta de teste, com a V41 oficial preservada.
2. Conferir importações/compilação C#, WPF e testes de aceitação.
3. Configurar a chave Google **somente nas configurações protegidas**.
4. Criar um programa de teste, locutor Google, rotina fixa
   `PlaylistCode` habilitada, com fala bem curta e nome distinto.
5. Confirmar que o mesmo código aparece no acervo e na grade futura
   após arrastar. Reabrir o programa e confirmar a posição/áudios fixados.
6. Movimentar item e rolar a playlist várias vezes; não podem reaparecer
   áudios ou comandos excluídos.
7. Medir previsão real, hora de início de geração, estado PRONTO e
   duração da voz; verificar cache sem cobranças repetidas.
8. Testar falha de internet, retirada da chave, exclusão da mídia e
   desativação do comando. Nenhuma falha pode travar o AR.
9. Manter os comandos dinâmicos bloqueados até validar origem atual,
   expiração e novo texto/voz por ocorrência com o disparador nativo.

O script `verify_tts_native_pilot.py` valida os ganchos esperados no ZIP
histórico antes de qualquer publicação. A validação estática não
substitui o teste real no Windows. **Não habilitar no ar sem homologação.**

## Reorganização aprovada — três ambientes (piloto de teste V5)

As três telas são separadas, conforme as fotos do operador:

**1. Locutor Inteligente no Estúdio:** o painel nativo mantém o visual
aprovado, mas remove as antigas demonstrações/categorias genéricas.
Exibe `TtsAcervoControl` com os códigos de receitas **habilitadas**,
agrupadas por programa, e os acessos **Central de Operações** e
**Ouvir refrão da próxima música** (somente se o botão anterior
já existir). Este acervo não deve inventar arquivos nem mostrar a
locução como áudio PRONTO antes da verificação real. A soltura no bloco
futuro ainda segue as restrições do piloto de TTS fixo.

**2. Central de Produção:** gera falas do programa individualmente ou em
lote, permite excluir uma ocorrência específica com confirmação e
arquivamento do JSON em `ArchivedEditions`, sem apagar o modelo,
comando ou o arquivo de áudio. A tela tem dicas de variáveis
`{{RADIO}}`, `{{PROGRAMA}}`, `{{DATA}}`, `{{HORA}}`,
`{{MUSICA_ATUAL}}`, `{{PROXIMA_MUSICA}}`, `{{TEMPERATURA}}` e
outras, distinguindo informação estável de fatos do AR que exigem
consulta no instante da reprodução.

O seletor de modelos oferece **GPT-6 Astra (máxima qualidade,
custo maior)**, **GPT-6.1 Sol (alta)** e **GPT-4.1 mini (econômica)**.
O roteiro usa instruções de locução desenvolvida e perfis por tipo de
quadro, rejeitando saídas de uma só frase para falas que exigem mais
conteúdo. IA nunca deve inventar fatos jornalísticos, clima ou música.
Revisar e aprovar textos continua sendo obrigatório no modo manual.
**Publicar fala fixa no acervo** cria código `@TTS_P0001` etc.,
armazenando o mesmo texto e modelo do locutor no cadastro nativo.
Falas dinâmicas não podem ser publicadas erroneamente como fixas.

**3. Locutores e Estilos:** a Central oferece uma janela própria para
guardar vários estilos por voz física e por programa, com instruções de
ritmo, emoção e personalidade; na produção, o estilo selecionado
alimenta o roteiro OpenAI e a instrução Google de voz com identidade
de cache distinta. As credenciais continuam salvas uma única vez no
Windows. Configuração de trilha **por programa** já existe na Central
administrativa. A trilha opcional por estilo/comando está cadastrável,
mas a mixagem da trilha por estilo ainda precisa ser integrada e testada
no motor de áudio (não é tocada automaticamente por esse cadastro).

### Limites de segurança ainda em vigor

- O motor de execução oficial e `MainWindow.xaml` continuam intactos.
- Falas dinâmicas de relógio, clima, músicas e teaser após intervalo
  **não estão liberadas ao AR automaticamente**, embora já existam
  políticas de frescor e identidade do item.
- A qualidade OpenAI **não** implica que o modelo selecionado esteja
  liberado para a chave API do operador. O erro de permissão indica
  selecionar GPT-6.1 Sol ou modelo autorizado.
- O recurso de refrão usa ainda a implementação anterior da pré-escuta;
  a lógica de procurar especificamente a música após o intervalo
  permanece pendente de adaptação e testes.
- O ZIP gerador Windows pode baixar o código e compilar, mas não
  constitui EXE validado. O teste da V41 sempre é fora do ar.
