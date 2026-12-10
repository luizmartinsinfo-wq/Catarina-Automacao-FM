# Catarina Automação FM 1.0.1 — manutenção

- Instalação padrão: `C:\Catarina Automação FM`. Os caminhos `GRADES` e `MAPAS` são definidos automaticamente quando ainda não configurados. Caminhos personalizados permanecem intactos. São criadas as pastas de acervo e recursos previstas, sem apagar arquivos. Os códigos padrão de acervo são cadastrados somente quando livres.
- Códigos iniciados por número, como `9DAD` e `5X`, são aceitos. Os comerciais `C000` a `C999` continuam reservados. O sufixo legado `-A` nos comerciais do MAPA é interpretado como rodízio do código base.
- Leitura de TXT com nomes semanais abreviados, inclusive DOM.txt, e nomes diários. Campos vazios separados por vírgula são ignorados. Erros reais de sintaxe ainda recebem diagnóstico.
- Áudios ou códigos ausentes passam a ser sinalizados e não impedem o carregamento dos demais itens válidos. A ausência não elimina o código original; erros estruturais continuam protegidos. Uma programação inteiramente sem áudio disponível não é carregada.
- Cadastro de pasta comum e conferência TXT com leitura em segundo plano. A atualização automática do acervo usa leitura por lote e evita reprocessar arquivos já conhecidos. A atualização manual explícita de pasta mantém sua janela de progresso.
- O motor de reprodução, mixagem, streaming, processamento de áudio e regras de horários fixos não foi alterado.

## Validação
Nove testes selecionados do núcleo em Linux passaram. O teste de regressão 1.0.1 realizou 48 verificações, inclusive leitura dos TXT reais fornecidos pelo operador (65 blocos GRADE e 53 MAPA). Os TXT da emissora não são distribuídos neste pacote. A interface Qt, instalação e reprodução em Windows ainda exigem compilação e teste. Não foi comprovada a causa específica dos reinícios relatados. Realizar backup e validar fora do AR antes da implantação.

Compilação Windows: CI UCRT64/Qt e Inno Setup na branch qt-1.0.1-instalador; FFmpeg baixado e verificado por SHA256. O pacote fonte não contém o instalador nem o FFmpeg.
