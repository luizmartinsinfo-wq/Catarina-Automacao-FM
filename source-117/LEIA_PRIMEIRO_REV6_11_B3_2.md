# Catarina Automação FM — REV6.11 B3.2

## Partida e calendário
- PLAY normal procura bloco com itens somente na data civil atual; se não houver próximo horário, usa o último horário com itens de hoje. Não usa ontem/amanhã para iniciar.
- GRADE/MAPA gerenciados por TXT: tenta recompor um dia atual inteiramente ausente com AR parado, fonte estável e sem pendências de identificação ou conflitos com histórico protegido. Não recria blocos isolados que o operador apagou. Se não puder recuperar, bloqueia PLAY e mostra aviso. Não apague o JSON operacional.
- IR À HORA abre com data e hora atuais. Escolha qualquer horário de hoje, inclusive passado; consulta também permite as próximas 24h. VISUALIZAR não altera reprodução. INICIAR DAQUI só habilita com GRADE parada, acesso autorizado, programação salva e data de hoje. Exibe o horário real do bloco e primeiro item antes de iniciar; se não houver horário exato, usa o primeiro bloco preenchido no horário seguinte (ou o último de hoje). MAPA precede GRADE quando têm o mesmo horário. Iniciar manualmente pode repetir itens; comandos FIXO mantêm as regras originais. O relógio real não é alterado.
- Continuidade normal após a partida mantém a ordem, inclusive na virada do dia. Não foi adicionada uma nova regra de interrupção em meia-noite.

## Meteorologia
Base B3.1 sem cartão; temperatura maior, cidade e rótulo SENSAÇÃO menores. Meteored preservada.

## Validação
Testes C++ executados no ambiente Linux: timeline (120 verificações), playlist V0.4 (53 verificações), rolling view R4 (OK). Interface Qt/Windows e áudio real ainda não compilados/testados neste ambiente. Código-fonte completo; não contém novo EXE. Testar fora do AR com cópia das configurações, sem substituir instalação em produção antes da validação.
