# Catarina Automacao FM R21Z18F REV2 — TESTE WINDOWS

Base: R21Z18E que ja foi testada no Windows. Modulo integrado: R21Z18F Qt6 + TTS.

## O que mudou

- Tela Produzir TTS: combos e entradas com alturas minimas; rolagem vertical em telas menores.
- Tela Prompts: rolagem vertical para edicao e campo para texto atualizado de cada comando.
- Botoneira TTS: area central prioriza os comandos, sem os paineis permanentes de caminho de dados.
- Rodape compacto: ATUALIZAR COMANDOS e DADOS TTS... (abrindo dialogo apenas quando necessario).
- Nao aparece o contador persistente de '0 atalhos'. Avisos temporarios desaparecem.
- Comandos configuraveis sem numero ou categoria predefinida, arrastaveis para a GRADE.
- Botao direito sobre cada comando: atualizar texto, editar cadastro completo ou excluir.
- Comandos DIARIOS: exige texto confirmado e atualizado na data especifica para gerar WAV.
- Comandos PERMANENTES: permitem reutilizacao, ex. vinheta, spot, chamada.
- Comando inserido na GRADE nao e apagado se faltar voz; audio invalido/antigo e IGNORADO e a programacao segue.
- Identidade por codigo e protecao por manifesto, SHA256 e data; sem reutilizar WAV de ontem.
- Ao salvar texto no botao, a tentativa de geracao dos itens futuros ja e solicitada pela Automacao.
- A Hora Certa cadastrada no TTS pode aparecer na botoneira. Na GRADE seu atalho insere a HORA CERTA NATIVA,
  que usa o relogio real e os bancos de voz ja cadastrados. O TTS Google da aba Hora Certa continua
  para geracao manual e requer chave Google autorizada. NAO ha voz Google em tempo real automatica na GRADE nesta REV2.
- Mensagem HTTP 403 explicada como falha de autorizacao Google; nenhuma chave foi alterada.
- Nao sao criados programas/Giros/presets automaticamente em instalacoes novas. Dados antigos sao preservados.

## Compilar no Windows 11

1. Mantenha a R21Z18E original em pasta separada como backup.
2. Extraia este ZIP em uma pasta NOVA.
3. Execute GERAR_EXE_WINDOWS.bat; o processo e local/offline e usa MSYS2/Qt6 ja instalado.
4. Se nao houver erros, abra dist/CatarinaFM_R21Z18F_REV2_TTS.exe.
5. Faca testes com a SAIDA AR DESLIGADA do transmissor.
6. Caso o build falhe, envie COMPILACAO_WINDOWS_LOG.txt completo.

## Roteiro de teste

1. Verifique se as listas 'Criar texto com', 'Prompt', 'Locutor' e 'Expressividade' ficaram legiveis.
2. Verifique que a botoneira TTS tenha apenas dois botoes no rodape e area maior para comandos.
3. Crie um comando TTS com Codigo GRADE (exemplo TTS_TESTE_01), configure locutor.
4. Arraste para GRADE musical; confirme insercao na posicao selecionada.
5. Atualize texto pelo botao direito, configure Diario, salve e confira geracao do WAV.
6. Sem texto atualizado/sem voz, confirme que a GRADE ignora o item e continua.
7. Teste um comando Permanente e confirme que a data nao o invalida.
8. Atualize o mesmo botao novamente: confirme codigo/posicao mantidos e WAV futuro refeito.
9. Exclua um comando em teste: confirmar que o item da GRADE nao toca WAV antigo.
10. Teste o comando Hora Certa em pre-escuta, sem ligar a emissora ao transmissor.

## Validacao e limites conhecidos

No ambiente Linux, o nucleo C++ passou por 76 de 76 testes CTest, incluindo 9 casos de validade TTS.
Esta REV2 nao foi compilada com interface Qt6 nem executada no Windows neste ambiente.
API Google 403 nao pode ser resolvida apenas com layout/codigo: a chave/projeto/modelo precisam de permissao valida.
Textos diferentes para varias ocorrencias do MESMO codigo requerem comandos/entradas distintas nesta REV2;
nao confundir reuso do botao com edicoes simultaneas e independentes no mesmo dia.
O primeiro teste deve permanecer isolado da SAIDA AR oficial.
