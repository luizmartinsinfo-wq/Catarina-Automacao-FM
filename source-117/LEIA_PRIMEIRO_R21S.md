# CATARINA AUTOMAÇÃO FM R21S — BARRA PERSONALIZÁVEL E ATALHOS INDIVIDUAIS

## Instalar / compilar no Windows 11

1. **Preserve a R21R.** Extraia o ZIP completo em uma pasta NOVA; não misture versões.
2. Abra `CATARINA_R21S_COMPLETA/COMPILAR_E_ABRIR_R21S.bat`.
3. A compilação usa o MSYS2/MinGW64 + Qt 6 local já instalado, sem internet, em cache exclusivo da R21S.
4. Se a compilação falhar, envie `COMPILACAO_WINDOWS_LOG.txt` da pasta extraída. NÃO substitua a versão em uso.
5. Só teste áudios com **SAÍDA AR ISOLADA** do transmissor.

## Entrega integral desta versão

**Barra principal de controles**: doze comandos na mesma linha, com ícones grandes coloridos semelhantes à referência enviada: INICIAR, PAUSAR/CONTINUAR, PRÓXIMO, STOP, VOLUME, SUBIR, DESCER, +ÁUDIO, +PAUSA, TXT/LEITURA, CENTRALIZAR e EXCLUIR. Se faltar largura, a própria barra apresenta rolagem horizontal, sem deslocar a Playlist. Todos encaminham as mesmas rotinas existentes da R21R; não alteram o motor de áudio.

**Personalização:** Ferramentas → Ajustes → **Barra de Comandos**. Estilos Moderno, Clássico, Compacto, Monocromático ou Personalizado; tamanho dos ícones; textos sob ícones; iluminação; cores principal/alerta; mostrar/ocultar apenas comandos opcionais; restaurar padrão. **Reordenar** arrastando um ícone sobre outro ícone da barra. Preferências persistidas em QSettings somente na R21S. Os comandos básicos INICIAR, PAUSAR, PRÓXIMO, STOP e EXCLUIR não podem ser ocultados.

**Atalhos individuais da botoneira:** botão direito no cartão → **EDITAR BOTÃO / ATALHO** → clique no campo "Atalho de teclado" e pressione a combinação, ex. `F1`, `F2`, `Ctrl+1`. Botão LIMPAR remove o atalho. O atalho funciona em qualquer uma das três abas da botoneira, enquanto a janela do estúdio estiver ativa. Confere duplicatas entre abas e bloqueia teclas reservadas para operação da GRADE (`T` e `Delete` sem modificadores), teclas de edição de texto e combinações do Windows. Não fica repetindo quando a tecla é mantida pressionada. É salvo com os dados de cada botão; ao excluir cartão o atalho também desaparece.

**Delete na Playlist**: herdado integralmente da R21R. Atua somente com foco na Playlist, remove só itens futuros e nunca apaga arquivo físico.

**Importação de dados**: preferir dados e configurações da R21R; não grava naquela instalação. Preserva pastas, GRADE/MAPA, preferências, a botoneira R21Q e as regras de mixagem.

## Testar primeiro

1. Inicie com o AR isolado e confira a sequência dos **12 ícones** e a rolagem em janela estreita.
2. Em Ajustes, troque estilo/tamanho/legendas/cores e arraste um ícone para nova ordem. Reinicie: confira se as escolhas permaneceram.
3. Personalize a saída de um botão como na R21Q, cadastre um áudio curto na botoneira e atribua `F1`. Troque para ABA 2 e pressione `F1` (sem abrir outro programa). Deve acionar o botão da ABA 1.
4. Tente cadastrar `F1` em outro botão: deve avisar conflito. Tente `T` e `Delete`: deve proteger. Teste `Ctrl+1` e LIMPAR.
5. Exclua o cartão do botão e confirme que o atalho não atua mais. Teste Delete na Playlist e T centralizar.
6. Teste PLAY, PAUSA/CONTINUAR, PRÓXIMO, STOP e os destinos individuais AR/BOTÕES/PRÉ-ESCUTA sem conectar à transmissão.

## Validação e limitações

- 48 testes do núcleo C++ aprovados no ambiente Linux, configuração `CATARINA_BUILD_GUI=OFF`. A nova interface usa Qt 6 e **não foi compilada ou validada em Windows neste ambiente**; os testes visuais/áudio acima são necessários.
- O MIX por marcadores dentro das etapas internas da Mini Playlist permanece pendente e não está sendo anunciado como implementado.
