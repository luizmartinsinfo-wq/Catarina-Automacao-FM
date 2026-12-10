# CATARINA AUTOMACAO FM R21Y — GRADE DIARIA, ACERVO E BIBLIOTECA

## Instalar e compilar no Windows 11
1. Extraia o ZIP completo em pasta NOVA, sem sobrescrever a R21X.
2. Execute **COMPILAR_E_ABRIR_R21Y.bat**. O Windows/MSYS2 compila a interface Qt 6.
3. Primeiro teste em saida AR isolada do transmissor.
4. Se falhar, envie **COMPILACAO_WINDOWS_LOG.txt** (relatorio completo).

## Biblioteca
- Categorias em ordem alfabetica, incluindo **HORA CERTA** (grupo H).
- Pastas organizadas A-Z DENTRO da categoria escolhida no Cadastro do Acervo.
- Cartoes de pastas compactos, sem espacamento grande entre linhas.
- Pasta cadastrada recebe novos audios por reconhecimento automatico incremental (verificacao a cada 30 segundos; os primeiros arquivos sao conferidos ao iniciar). Codigos existentes sao preservados.
- Comercial segue regra C000-C999; audio novo sem codigo comercial valido continua pendente de revisao.
- O editor de marcadores tambem tenta vincular automaticamente o novo audio.

## GRADE diaria editavel — TXT unico POR DATA, SEM subpastas
- Formato: `GRADE/dd-mm-aaaa.txt` (por exemplo `GRADE/21-11-2026.txt`).
- O Catarina cria o TXT ao carregar uma GRADE existente para o dia, quando ele ainda nao existe. Arquivo editado NUNCA e sobrescrito pelo programa.
- **GRADE/SEGUNDA.txt**, demais modelos semanais e a pasta MAPA permanecem intocados.
- Em Ajustes > Playlist e Mapa: **ABRIR TXT DE HOJE** abre o TXT diario; **ATUALIZAR GRADE AGORA** confere as alteracoes.
- O programa verifica automaticamente em intervalo configuravel (padrao 30 segundos) e faz uma segunda observacao apos 1,2 segundos, aplicando mudancas somente a itens futuros e protegendo o AR e o historico.

Exemplo de conteudo do TXT diario:

```text
# Grade musical desta data
14:00 # PROGRAMA: Tarde Especial
    MUSIC
    Amado Batista - Folha Seca
    M000123
    HORA
    PAUSA
14:15
    VHT
```

- `MUSIC`: sorteia uma musica da pasta de codigo MUSIC, fixando a escolha.
- `Amado Batista - Folha Seca`: identifica pelo nome EXATO do arquivo sem extensao (ignorando maiusculas e acentos). Se dois arquivos diferentes tiverem o mesmo nome, use o codigo individual para evitar ambiguidade.
- `M000123`: codigo de um arquivo (use seu codigo real; ilustrativo).
- `HORA`: pasta HORA CERTA cadastrada, com gravacoes disponiveis para sorteio.
- `PAUSA`: comando de parada manual.
- Pode repetir intencionalmente a mesma musica em linhas distintas.
- Item inexistente fica marcado como ausente. Nao inventamos um substituto.
- `TXT` de Leitura ja inserido pela interface pode ser exportado em sintaxe `[TXT:C:\caminho\leitura.txt]`, com caminho real.
- MAPA segue seu proprio modelo: o TXT da data editavel aqui representa a GRADE musical.

## Botoneira
- Correcao no agendamento do QAudioDecoder para processar arquivos de audio sequencialmente, com segunda tentativa para ondas vazias. A onda exibida continua sendo REAL, nunca sintetica. A disponibilidade depende do codec Qt instalado.

## Catarina Maker / JSON
- **NAO incluida** a implementacao do aplicativo separado Catarina Maker (nao ha seu codigo-fonte neste projeto).
- O contrato para o Maker esta em `CONTRATO_FUTURO_CATARINA_MAKER.md`.
- Maker devera consultar o JSON operacional SOMENTE para leitura; gerar o mesmo `GRADE/dd-mm-aaaa.txt`; importar os modelos da GRADE/MAPA e os codigos do Acervo.
- O Catarina Automacao continua responsavel pelo JSON operacional e pelo AR.

## Hora Certa dinamica
- Categoria/acervo HORA CERTA e comandos de pastas de audios gravados ja podem ser utilizados.
- Geracao TTS dinamica por comando `+HC` continua pendente para a etapa de integracao TTS; esta versao nao promete gerar voz automaticamente.

## Validacao
- 51 testes automatizados do nucleo C++ em modo Debug no ambiente de preparacao, sem falhas.
- A interface Qt 6 e as saidas reais dependem de compilacao e testes no Windows.
