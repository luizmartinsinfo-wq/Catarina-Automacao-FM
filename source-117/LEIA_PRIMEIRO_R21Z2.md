# CATARINA AUTOMAÇÃO FM R21Z2 — TEMPO E LUA NO ESTÚDIO

## Iniciar no Windows 11
1. Descompactar em **uma pasta nova** (não substituir a versão em operação).
2. Executar `COMPILAR_E_ABRIR_R21Z2.bat` com MSYS2/Qt6 já instalados.
3. Testar com a saída AR **isolada do transmissor**. Não usar em produção até validar compilação e reprodução.
4. Enviar `COMPILACAO_WINDOWS_LOG.txt` caso apareça erro.

## Melhorias visuais do clima
- Temperatura em destaque (34 px) no cabeçalho do Estúdio.
- Ícones coloridos de sol, nuvem, chuva, além de estado noturno.
- Condição resumida e indicação da origem/horário (`PREVISÃO MET HH:mm` ou `VALOR MANUAL`).
- Metadados adicionais: umidade, cobertura de nuvens e vento, quando enviados pela MET Norway; consulte ao passar o mouse sobre o valor da temperatura.
- Previsão modelada **não** é apresentada como leitura observada em estação. A obtenção de dados oficiais de estações INMET/Epagri ainda depende de confirmar o serviço público de dados e sua disponibilidade na máquina da rádio.
- Continua exigindo aceite dos termos MET Norway e respeitando o cache/`Expires`.

## Fase lunar automática
- Fase calculada localmente por algoritmo astronômico (longitude lunar/solar; aproximação Meeus), sem rede; iluminação estimada exibida em dica de ferramenta.
- Desenho da iluminação na orientação do Hemisfério Sul e fase em português.
- Atualizada a cada 15 minutos, inclusive se a virada de data ocorrer com o programa aberto.

## Versões anteriores
- Correções de compilação R21Z1 para RDS e Hora Certa permanecem incorporadas.
- Importa dados e ajustes anteriores da R21Z1 sem sobrescrever arquivos já existentes nesta versão.
- **Não** incorpora ainda o novo módulo multiusuário ou o backup integral de migração solicitado; essas funcionalidades continuam pendentes de implementação e homologação.

## Validação
- Núcleo C++ compilado com 54 testes aprovados, incluindo teste da fase lunar de 21/11/2026.
- Interface Qt6/Windows não disponível para compilação no ambiente de preparo; a compilação final ocorrerá no Windows da rádio.
