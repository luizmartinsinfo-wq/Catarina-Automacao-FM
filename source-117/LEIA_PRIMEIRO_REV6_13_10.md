# REV6.13.10 — Memória, Acervo e Botoneira
Base aprovada: REV6.13.9. Sem mudanças no motor AR, mixagem, onda principal, grade oficial, salvamento transacional ou regras musicais. Vinhetas pontes automáticas adiadas.

- Botoneira: geometria da onda reutilizada entre atualizações de progresso, mesma escala e aparência; timer visual somente quando há reprodução na aba selecionada, sem alterar reprodução em outras abas. Ondas de cartões removidos ou substituídos deixam o cache e a fila; análise já em curso termina normalmente. Cache auxiliar configurado por custo (1.048.576 amostras), não é um limite para toda a memória da botoneira, pois cartões ativos mantêm suas próprias referências. Tentativas são descartadas quando terminam.
- Acervo: cache de duração em RAM com 4.096 entradas, dados QSettings preservados; nomes normalizados uma vez por lista de pasta, ocultação somente quando muda, pesquisas globais em lotes de até 200 passos e orçamento cooperativo de 8 ms, com intervalo de 10 ms. Uma chamada de disco/rede isolada ainda pode exceder esse orçamento. Limpa listas ocultas ao voltar à raiz ou trocar permissões.
- Rodapé de última execução: cache de consulta de até 8.192 entradas; histórico persistido continua intacto.
- Nenhuma promessa de redução de memória total ou de latência sem medição no Windows. Testes de regressão do núcleo: 6/6 aprovados; mudanças Qt precisam da compilação e teste de interface.

## Testar fora do ar
1. Abra uma cópia de segurança dos dados; teste atalhos, loops, troca de abas e botão que inicia a GRADE. O áudio de outra aba deve seguir normalmente.
2. Adicione, substitua e remova cartões; confira a onda e a duração, inclusive arquivos ausentes.
3. Pesquise em pastas grandes, use busca global e volte à raiz. Confira seleção e pré-escuta.
4. Compare CPU/RAM no monitor após várias horas, com o mesmo acervo e programação da revisão anterior.
