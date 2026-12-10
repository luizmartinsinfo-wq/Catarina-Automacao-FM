# Catarina Automação FM — REV6.13.7A

Base: REV6.13.7 aprovada. Correção isolada do balão meteorológico no cabeçalho.
- Removido o envio do diagnóstico bruto da API para o tooltip da temperatura.
- Temperatura, cidade, sensação, mínima/máxima, chuva e fonte usam um resumo com até quatro linhas, 44 caracteres por linha e fonte de 11 px.
- Dados meteorológicos, consulta, cache, TTS, fase lunar, layout, playlist, regras e motor de áudio permanecem intactos.
- Compilar com GERAR_EXE_WINDOWS.bat. Executável identificado: CatarinaFM_R21Z18F_REV6_13_7A_METEOROLOGIA.exe.
- Validação visual Windows pendente: passar o mouse sobre temperatura, sensação, chuva, fonte e cidade; conferir que não aparece o relatório técnico. Testar com dados disponíveis e indisponíveis.
