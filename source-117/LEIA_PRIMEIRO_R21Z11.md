# Catarina Automação FM — R21Z11 (auditoria da sincronização diária)

**Esta é uma versão de diagnóstico e correções adicionais, não uma validação final do áudio no Windows.**

## O que mudou

1. Atualização por TXT com o mesmo número de itens compara slots por posição em blocos manuais com baseline verificável, evitando conflito falso quando existem vinhetas repetidas.
2. Quando o operador escolhe **USAR TXT (SUBSTITUIR)** para um bloco legado, a cópia da origem fica registrada após a reconciliação e a marca manual legada é retirada **somente desses blocos conciliados**. Os próximos ciclos não repetem indefinidamente a pergunta.
3. Itens com nome ambíguo mantêm o áudio antigo; não impedem substituições válidas no mesmo bloco com correspondência segura.
4. Clique **ATUALIZAR GRADE AGORA**: relatório por posição gerado em `COMPROVACAO/DIAGNOSTICO_SYNC_R21Z11.txt`. O TXT lido, a faixa anterior, a solicitada e a conciliada são registrados, assim como as causas de bloqueio. Não inclui áudio, cadastro de usuário ou senha.
5. A migração dá prioridade à R21Z10 antes das versões mais antigas, preservando os dados da versão mais recente sem modificar a instalação anterior.
6. Se uma mesclagem **antiga** deixou uma musica extra com identificador criado pelo proprio Catarina, a atualizacao manual pode oferecer **USAR TXT (REMOVER EXTRA ANTIGA)**. So aplica apos confirmacao e somente nos blocos que podem ser conciliados com seguranca. Se realmente houve edicao manual da Playlist, escolha MANTER.
7. Os testes C++ têm `assert` ativo também no Release (fixando a falsa sensação de sucesso das compilações anteriores); dois cenários de regressão novos, inclusive leitura real de GRADE diária e ambiguidade de vinhetas.

## COMO TESTAR

- Extraia este ZIP em uma pasta nova, sem substituir a versão que toca na rádio.
- Execute `GERAR_EXE_WINDOWS.bat`. Compilação utiliza o MSYS2/Qt6 já instalado.
- Se compilar, abra `dist/CatarinaFM_R21Z11_SYNC_DIAGNOSTICO.exe` com a saída AR desconectada do transmissor.
- Altere somente uma música no arquivo configurado da GRADE do dia (`GRADE/dd-mm-aaaa.txt`). Salve o arquivo.
- Use **ATUALIZAR GRADE AGORA** e observe o próximo bloco na Playlist.
- Se a tela identificar origem legada sem baseline e você alterou somente o TXT, escolha **USAR TXT (SUBSTITUIR)**. Essa confirmação não pode mudar o NO AR nem o histórico.
- Se ainda aparecer a faixa antiga, envie o arquivo `COMPROVACAO/DIAGNOSTICO_SYNC_R21Z11.txt` junto com o TXT da data. Ele identifica por horário e posição por que o item não foi substituído; não é necessário enviar os áudios.

**IMPORTANTE**: versões anteriores podem ter criado áudio duplicado por mesclagem antiga. A R21Z11 não elimina automaticamente uma duplicação histórica sem confirmação, para não apagar uma edição manual verdadeira.

Motor e núcleo C++ verificados em Linux/Debug; interface Windows Qt6 não pode ser validada aqui. Não utilizar direto em transmissão sem teste isolado.
