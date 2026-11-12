# Catarina — Central de Produção TTS (desenvolvimento isolado)

## Proteção da V41 em teste

**NÃO MODIFICAR a grade**, seus métodos de edição, rolagem, centralização,
previsão, visual nem execução. Este módulo está em `tts-center/**`.
**Nenhum EXE será gerado** sem pedido e autorização expressa.

Esta primeira entrega é o **domínio e protótipo de roteiro**, ainda sem
interface WPF, ligação real com o histórico do motor de AR ou chamada de APIs.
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

A apresentação WPF, permissão/autenticação e adapter do acervo **ainda faltam**;
o módulo-base não finge que existe gerenciamento de usuários já implementado.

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

## Primeira implementação entregue

- `src/Catarina.TtsCenter/Models.cs`: locutores, programas, tipos de fala,
  prompts separados de exemplos, modos de execução, códigos, exportação JSON.
- `src/Catarina.TtsCenter/TopTenCueComposer.cs`: valida roteiro 10→1,
  verifica histórico real fornecido pelo adapter e próxima fila,
  prepara instrução da locução e **bloqueia fatos não comprovados**.
- `tests/Catarina.TtsCenter.Acceptance`: testes de progressão 10→1,
  intervalo, resumos, mudança de ordem, metadados divergentes e encerramento.

**Ainda por implementar:** armazenamento seguro/administração, interface
profissional, contexto AR concreto, engine de texto/fala, template resolver,
deduplicação, integração manual/automática com comandos atuais, histórias
completas após reinício e testes no Windows. Nenhuma dessas pendências
deve alterar a grade aprovada.

### Teste isolado de código (sem EXE do Catarina)

```powershell
dotnet run --project tts-center/tests/Catarina.TtsCenter.Acceptance/Catarina.TtsCenter.Acceptance.csproj -c Release
```
