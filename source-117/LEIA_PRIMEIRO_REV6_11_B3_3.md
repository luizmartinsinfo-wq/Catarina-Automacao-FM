# REV6.11 B3.3 — Recuperação do dia civil com itens pendentes

Base: REV6.11 B3.2. O aviso "Dia atual ausente: fonte pendente ou historico protegido" podia bloquear toda a recuperação por causa de um item não resolvido em um bloco distante.

- Somente se a data atual estiver inteiramente ausente, a reprodução estiver parada e a recuperação estiver habilitada: restaurar os blocos da fonte com marcadores explícitos de pendência sem caminho, duração zero e tipo Other.
- Pelo menos um item resolvido deve existir no dia; índices inválidos, marcadores inseguros e IDs protegidos continuam bloqueados.
- Marcadores pendentes são ignorados na reprodução e não interpretados como comandos.
- A sincronização normal pode substituir o marcador após regularizar o cadastro.
- Preservados os outros dias, backups, regras de proteção, Meteorologia e Iniciar daqui.
- O rodapé diferencia histórico protegido de pendência recuperada.

Validação: 133 verificações em tests/timeline_tests.cpp, compiladas e executadas com g++ C++20 no Linux. A interface Qt, o manifesto real do estúdio, a reprodução e a compilação Windows não foram testados aqui.

Execute GERAR_EXE_WINDOWS.bat. Teste fora do AR. Não apague JSONs, TXT ou configurações. Se ainda houver bloqueio, envie o aviso completo e os TXT do dia para diagnóstico.
