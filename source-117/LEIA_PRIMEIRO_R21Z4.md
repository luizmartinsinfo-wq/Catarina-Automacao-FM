# CATARINA AUTOMAÇÃO FM R21Z4 — LEITURA/TXT E HORA CERTA NO BLOCO COMERCIAL

Esta versão completa mantém todos os componentes da R21Z3 (Usuários, Hora Certa por locutor, meteorologia, RDS, backups rápidos e GRADE diária), e corrige bloqueios à inserção de comandos operacionais no MAPA.

## O que mudou

- **LEITURA/TXT** aceita inserção tanto na GRADE musical quanto no **MAPA comercial**, arrastando da Biblioteca ou pelo seletor de arquivos. Preserva a mini playlist Entrada > Trilha > Saída.
- **HORA CERTA** (voz aleatória ou pasta de locutor) aceita arrastar para o bloco comercial; consulta o relógio real ao entrar no AR. Os códigos de vozes cadastrados continuam intactos.
- **MAPA TXT** também reconhece `[TXT:caminho/do/arquivo.txt]`, `HORA_CERTA`, `HC_CARLOS` ou outro código de pasta de voz cadastrada, e `PAUSA`. Exemplo:

```text
14:15 C001 [TXT:C:/Catarina/LEITURA/TXT/Boletim Rural.txt] HC_CARLOS C002
```

- Os comandos permanecem no ponto em que foram inseridos no bloco, não se transformam em spots nem em sorteios de música.
- O motor respeita a barreira de pré-carregamento da Leitura e da Hora Certa, preservando ordem e histórico.
- Blocos comerciais e modelos semanais não são alterados automaticamente por inserir itens manualmente.
- Dados de usuários e programação da R21Z3 são copiados apenas na primeira abertura de uma R21Z4 nova, sem modificar a instalação original.

## Testes

O teste automatizado `MapaLeituraHoraCertaR21Z4` verifica: resolução no MAPA TXT, ordem de **comercial > LEITURA/TXT > HORA CERTA > PAUSA > comercial**, proteção do item NO AR e inserção manual em bloco comercial.

O pacote é fonte completa e possui os scripts de compilação local Windows 11 (MSYS2/Qt6); o EXE precisa ser gerado na máquina com Qt6. Testar com AR isolado do transmissor.

## Como compilar

1. Extraia em pasta nova.
2. Execute `GERAR_EXE_WINDOWS.bat` (compila e abre a pasta `dist`, não substitui versão em uso).
3. Para compilar e iniciar o programa, use `COMPILAR_E_ABRIR_R21Z4.bat`.
4. O EXE identificado será `dist/CatarinaFM_R21Z4_TXT_HORA_CERTA_MAPA.exe`.
5. Se houver erro, envie `COMPILACAO_WINDOWS_LOG.txt`.

**Ainda pendentes como projetos separados:** backup geral incremental e migração integral de áudios, controle avançado de permissões em nível Windows, reinício do executável sem corte do motor AR.
