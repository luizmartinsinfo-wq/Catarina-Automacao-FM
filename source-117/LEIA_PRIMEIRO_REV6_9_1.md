# REV6.9.1 — Interface, comandos, usuários e ícone

Base: REV6.9. Não alterar cadastros, arquivos de voz ou dados da programação durante a extração. Faça backup antes de testar. Compile em pasta separada com GERAR_EXE_WINDOWS.bat. O EXE identificado é CatarinaFM_R21Z18F_REV6_9_1_INTERFACE_COMANDOS.exe.

## Alterações
- Biblioteca: HORA CERTA nativa aparece uma única vez em COMANDOS, junto de PAUSA e da pasta LEITURA/TXT quando visível. Os bancos permanecem no Acervo; a busca geral não apresenta as gravações internas dos bancos. Ao soltar HORA CERTA, escolha automática (voz do programa, se definida; sorteio nativo caso contrário) ou um banco específico. O destino da inserção é fixado antes da escolha. Cancelar não insere nada. Hora Certa Google e os atalhos TTS continuam na aba TTS.
- Categoria GERAL no cadastro do Acervo, com código sugerido GERAL. Não muda a categoria de pastas existentes. Atenção: executáveis antigos podem não reconhecer a categoria nova, portanto preserve backup do cadastro anterior antes de cadastrar uma pasta GERAL.
- Menu Admin > Gerenciar usuários e pastas ou Configurações > Estúdio e Visual > VISIBILIDADE E PERMISSÕES POR USUÁRIO. Edite o perfil, marque os módulos visíveis e salve. A GRADE e os controles essenciais permanecem. As permissões operacionais continuam separadas da visibilidade. Perfis antigos mantêm a leitura habilitada, mas a produção TTS manual para operadores exige autorização explícita; administrador continua com autorização integral. O motor e a preparação automática TTS independem da visibilidade.
- Preferências salvas no cadastro existente de usuários (usuarios_operadores_v1.json), mantendo formato schema 1 e os campos anteriores. As opções de VU e waveform previamente salvas nos ajustes gerais continuam a ser respeitadas.
- Ferramentas de prévia de mixagem de laboratório deslocadas para Diagnóstico > Diagnóstico avançado; atalho LAB retirado do menu da GRADE. Mantidas para manutenção, sem remover o mixer, as saídas ou a segurança do AR. Não foram removidos os testes automatizados do projeto.
- Ícone ICO multirresolução no recurso Windows e ícone da janela Qt. Marca reaproveitada da captura fornecida; para maior nitidez, substituir pelos arquivos de logo originais em revisão posterior.

## Testar no Windows (saída AR isolada)
1. Compilar e abrir o EXE identificado; verificar ícone e título.
2. Confirmar as trilhas individuais e cartões da REV6.9, sem regenerar voz por causa desta revisão.
3. Conferir COMANDOS, arrastar Hora Certa, escolher voz específica e automática; cancelar uma escolha e conferir que nada foi inserido.
4. Criar pasta temporária GERAL; cadastrar, fechar e abrir, inserir um áudio de teste.
5. Criar operador de teste; desmarcar Pontualidade, Leitura e TTS, ocultar Botoneira e testar expansão dos painéis. Trocar para administrador e confirmar retorno das preferências do perfil. Confirmar que a geração automática e a execução AR não são interrompidas. Negar produção TTS e testar menus de edição/atualização.
6. Conferir Diagnóstico avançado e saídas de áudio existentes.

## Validação local
Seis testes executados: cadastro de pastas, Hora Certa sem frase, categoria GERAL (cadastro/scan/salvar/reabrir/resolver), identidade TTS, ganho TTS sem limitador global e política de validade TTS. Os três últimos foram compilados sem NDEBUG. Todos passaram. Interface Qt6, permissões em execução e recursos do EXE Windows ainda não testados: ambiente sem Qt6. Não foi gerado executável.

## Pendências
Categorias arbitrárias personalizadas, permissões mais granulares de edição de GRADE/MAPA, controle visual individual de cada botão da barra e sorteio forçado independente da voz do programa não entram nesta revisão. Mini playlist TTS e novas variáveis ficam para próximas etapas.
