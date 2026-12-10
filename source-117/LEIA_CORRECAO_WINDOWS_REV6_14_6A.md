# REV6.14.6 — correção de compilação Windows (hotfix A)

Base: pacote experimental REV6.14.6.
Log: COMPILACAO_WINDOWS_LOG(20261205-005140).txt.
O cabeçalho windows.h importado pelo banco de ícones expõe a macro legada `near`. A variável local homônima em MainWindow::refreshFixedIndicator() gerou cinco erros de compilação no MinGW. Renomeadas a declaração e três referências para `fixedWithinFiveMinutes`, sem mudar as condições ou o comportamento.

Nenhum outro arquivo de código foi alterado. A GRADE, MAPA, configurações, recursos e pendências da REV6.14.6 permanecem os mesmos. O BAT e nome do EXE permanecem iguais para preservar o processo de compilação.

Verificação: quatro substituições exatas, reversíveis byte a byte; integridade do ZIP; teste isolado C++ com macro `near` definida. Não foi compilada a interface Qt/Windows neste ambiente. O resultado de 104 testes do núcleo incluído no pacote original é histórico, não uma nova execução do hotfix.

Extraia sobre a pasta de fontes da REV6.14.6 (não sobre a instalação em operação), ou em uma pasta separada. Rode GERAR_EXE_WINDOWS.bat. Não é necessário reinstalar Qt/MSYS2 ou apagar o cache de build. Valide o EXE fora do AR.
