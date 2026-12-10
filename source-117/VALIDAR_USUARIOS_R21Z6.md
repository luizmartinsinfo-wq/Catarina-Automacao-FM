# Validar usuarios R21Z6 (Windows com Qt6)

Testes de comportamento solicitados. Fazer todos com saida AR desconectada da transmissao.

1. **Instalacao nova:** sem cadastro existente, deixar a senha do Administrador vazia e confirmar o aviso. Reiniciar e entrar selecionando Administrador > Entrar sem campo de senha.
2. **Novo operador sem senha:** Administrador > Gerenciar usuarios > Adicionar operador. Inserir nome, selecionar pastas e salvar sem definir senha. Trocar para esse operador e entrar sem senha.
3. **Operador com senha:** definir senha de 8 ou mais caracteres; selecionando-o, campo Senha deve aparecer; senha errada nao deve autenticar.
4. **Administrador com senha existente:** deve continuar exigindo a senha antiga ate que seja removida explicitamente no Gerenciar usuarios > Administrador > Alterar / remover senha > campo vazio > Confirmar > Salvar.
5. **Remocao:** apos remover a senha do Administrador, trocar de usuario e selecionar Administrador; entrar sem senha. Reiniciar e repetir.
6. **Cancelar alteracao de senha:** nao pode remover nem substituir a senha anterior.
7. **Operador sem privilegios:** somente suas pastas devem aparecer, sem editar GRADE, MAPA, Acervo ou ajustes.
8. **NO AR:** tocar musica em AR isolado, trocar operador, e verificar que o audio nao para, nao reinicia e nao pula de faixa.
9. **Cadastro corrompido:** cadastro com salt preenchido/hash vazio, sem administrador ou duplicado deve bloquear e nao autenticar silenciosamente.

Sem senha, qualquer pessoa com acesso ao computador pode entrar como Administrador e obter controle total. Este comportamento foi solicitado pela radio; recomenda-se senha para o perfil administrativo na operacao real.
