# Catarina Automação FM — REV6.11 B4

Base: REV6.11 B3.4. Revisão exclusiva da organização dos ajustes, sem modificar o motor de reprodução, consulta Meteored, registro da última execução, GRADE/MAPA ou dados TTS.

## Novidades
- Menu lateral compacto com 17 áreas, ordenadas por assunto. Busca de áreas por palavras-chave sem distinção de acentos; clique no resultado para abrir.
- Meteorologia em seção exclusiva: chave, cidade, atualização e aparência. Hash e unidades em ajustes técnicos recolhidos.
- Catarina TTS: atalhos do Estúdio e APIs, ganho de voz, compressor, trilha e antecedência da Hora Certa.
- Emissora: logo e acesso ao cadastro de dados da rádio e equipe real, separado das APIs no Estúdio TTS. Não há duplicação do cadastro.
- Usuários e permissões em seção exclusiva. Botoneira e leitura: atalhos para as abas do painel operacional, respeitando a visibilidade/permissões existentes.
- Manutenção da GRADE separada das ferramentas de operação. Diagnósticos permanecem em Avançado.
- IDs originais de navegação mantidos, assim como chaves QSettings, arquivos e credenciais.

## Testes
Foram compiladas e executadas 7 suítes C++ sem Qt (TimelineCore, QueueV03, ContratoDiarioV095, JanelaMovel24hR4, CodigosTtsGradeR21Z18F, TtsVozProcessamentoRev68, ValidadeDiariaTtsR21Z18FRev2); todas passaram. Conferência estática: 17 páginas/IDs sem duplicatas e mesmas chaves de configuração do mainwindow.cpp. Comparação de conteúdo com a B3.4: somente mainwindow.cpp, tts_integrated.hpp e tts_production.cpp modificados, além deste documento novo.

Não compilado com Qt 6.8/Windows neste ambiente. Antes do AR, compile com GERAR_EXE_WINDOWS.bat e confira:
1. Abrir ajustes, pesquisar cidade, ganho de voz, backup e WhatsApp; clicar em cada resultado, limpar a busca e usar o botão de volume da playlist.
2. Confirmar a cidade e a chave Meteored existentes. Testar troca de cidade e abertura dos ajustes técnicos.
3. Abrir Estúdio TTS e APIs e modelos; conferir cadastro da emissora/equipe e os prompts. Verificar ganho e trilha.
4. Verificar permissões e atalhos de módulos, configurações antigas, início do dia e rodapé da última execução.
5. Reproduzir fora do AR e conferir se todas as configurações permanecem após reiniciar.

Não apague TXT, JSON nem credenciais. Faça backup antes de trocar a versão. Não inclui executável. Streaming/retransmissão da Voz do Brasil não implementados nesta revisão; próximos na REV6.12.
