# Catarina Automação FM — R21Z6 | SENHA OPCIONAL

**Correção solicitada:** administrador e operadores podem ser cadastrados e acessar o programa sem senha.

## Primeira abertura

- Quando nenhum usuário está cadastrado, o programa solicita a configuração do Administrador.
- Na janela de senha, **deixe em branco** e confirme **Sim** para usar o Administrador sem senha.
- Se preferir proteger, informe uma senha com pelo menos 8 caracteres e repita na confirmação.
- Sem senha, a escolha do usuário e o botão **Entrar** são suficientes; o campo de senha desaparece.

## Usuários já existentes

- A senha existente **não é removida automaticamente**. Entre com o Administrador atual, abra **Gerenciar usuários**, selecione **Administrador** ou um operador e clique em **Alterar / remover senha**.
- Deixe a senha em branco, confirme **Sim** na advertência e clique em **Salvar** para remover a senha.
- No cadastro de **novo operador**, a senha é opcional desde o início.
- Se a senha ainda existir, o login continuará exigindo-a até que o Administrador a remova. Não é criada senha padrão.

## Segurança e som NO AR

- Perfis sem senha não são uma barreira contra alguém com acesso físico ao computador: **qualquer pessoa poderá selecionar Administrador e ter acesso total** se ele ficar sem senha. É uma escolha explícita da rádio.
- Permissões de operadores e visibilidade de pastas permanecem aplicadas ao usuário selecionado. A troca de usuário não reinicia a grade nem interrompe a saída AR.
- Cadastro de usuários corrompido continua bloqueando o acesso, em vez de liberar perfis.
- O arquivo existente `usuarios_operadores_v1.json` permanece compatível com as senhas anteriores (PBKDF2).

## Teste Windows

1. Extraia o pacote em pasta nova, sem sobrescrever a R21Z5.
2. Rode `GERAR_EXE_WINDOWS.bat`; o nome de saída será `dist/CatarinaFM_R21Z6_USUARIOS_SENHA_OPCIONAL.exe`.
3. No aplicativo, teste Administrador sem senha, operador sem senha, outro operador com senha, remoção de senha existente e mudança de operador enquanto a saída AR está isolada.

**Importante:** este ZIP é o código completo e o gerador do EXE. A compilação Qt6 e a validação de áudio no Windows continuam necessárias antes de colocar no ar.
