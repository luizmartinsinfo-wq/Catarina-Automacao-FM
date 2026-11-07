# Catarina Automação FM — Nativo (protótipo 01)

Primeira base **separada** do Catarina Automação FM R4P47, para Windows 11.
O objetivo é migrar com segurança, mantendo a aparência e os dados existentes.

## O que esta base já implementa no código

- Janela WPF com a paleta e a divisão visual do Estúdio atual.
- Biblioteca local de MP3/WAV (pasta selecionada pelo operador).
- Inserção na grade por dois cliques ou arrastar e soltar; mover e excluir.
- Reprodução sequencial por WASAPI, Play, Pausa, Próximo e Stop.
- Loop individual para itens da grade, com indicação visual e avanço manual por Próximo.
- Crossfade experimental de 0 a 6 segundos com dois decks WASAPI e volumes independentes por deck.
- Análise de silêncio opcional e em segundo plano (inícios/finais de MP3/WAV), sem alterar originais.
- Prévia da GRADE TXT das próximas 24 horas, somente leitura, respeitando arquivo por data ou dia da semana.
- Consulta combinada GRADE/MAPA 24 horas e resolução de códigos pelo cadastro.json original, sem reproduzir automaticamente.
- Preparação manual de blocos TXT com códigos de arquivo únicos, somente após confirmação; bloqueia comandos dinâmicos,
  múltiplas versões, arquivos ausentes e horários rígidos até que o agendador/rodízio estejam prontos.
- Pré-escuta separada, com dispositivo e volume próprios.
- Saída auxiliar para disparo independente do arquivo selecionado no acervo.
- Salvamento **somente** em `%LOCALAPPDATA%\CatarinaNative\prototipo.json`.

## Limites deliberados desta primeira etapa

**Não utilizar para transmissão ao vivo.** A base ainda não recebeu testes de
execução real no Windows, testes prolongados de transições, trilhas de fundo,
painéis móveis, integração com TTS, grade TXT/MAPA e recuperação de falhas do
motor. Essas são etapas seguintes, e não funcionalidades concluídas.

Nenhum arquivo da instalação atual, `%APPDATA%\CatarinaAutomacao`, TXT GRADE,
MAPA, cadastro ou MP3 existente é alterado pelo protótipo.

## Requisitos para teste posterior, com aprovação do operador

- Windows 11 e SDK do .NET 10, com ferramentas para WPF.
- Restaurar o pacote NuGet NAudio 3.3.0.
- `dotnet publish Catarina.Native.csproj` pela ação Windows no GitHub, autorizada
  em 7 de novembro de 2026 **somente para o protótipo de testes**.

## Critérios de aceitação para avançar

1. Escutar a saída AR e a pré-escuta em dispositivos diferentes.
2. Inserir, mover, excluir e pré-ouvir sem alterar a transmissão.
3. Passar por arquivos ausentes sem travar a fila.
4. Testar fades, loop e 24 horas contínuas antes de qualquer uso no ar.
5. Confrontar as configurações e a grade atual com a versão nativa antes da migração.

O programa atual continua como referência oficial. A compilação de teste
não substitui ou instala automaticamente nenhum programa.
