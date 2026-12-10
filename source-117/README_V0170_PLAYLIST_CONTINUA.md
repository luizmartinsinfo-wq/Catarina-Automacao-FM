V0.17.0-R1: hotfix de compilacao do mainwindow.cpp. Detalhes em HOTFIX_R1_COMPILACAO.md.

# CATARINA AUTOMACAO FM V0.17.0 — PLAYLIST CONTINUA INTEGRADA

Base: V0.16.3, sem alterar a V0.16.1 aprovada.

## O que foi implementado no PLAY principal

- Uma sessao Qt de pre-carregamento continuo por lotes de 6 audios, conectada ao cursor da playlist oficial.
- A leitura futura atravessa blocos musicais e comerciais, inclusive blocos vazios, sem realinhar horario nem gerar vinhetas virtuais.
- Passagem entre diferentes blocos e entre musica/vinheta/comercial e sequencial; dentro de um bloco, musica->musica usa MIX configurado e marcadores.
- A fila respeita PAUSA, TXT/TTS, itens sem arquivo e FIXO; esses comandos continuam entregues ao motor operacional legado.
- Os decks ja preparados ficam protegidos por ID: edicoes que alterariam seu trecho sao recusadas atomicamente, sem desligar o que esta tocando. Itens apos o trecho carregado continuam editaveis.
- Os decks terminados sao liberados para nao manter centenas de players abertos nas 24 horas.
- Com o fim da sessao em barreira ou pre-carga falha, o cursor continua pela programacao original, sem reiniciar o dia. Podem ocorrer intervalos quando nao ha pre-carga valida.
- Reducao de soma de ganhos na sobreposicao; isto NAO e um limitador true-peak.
- Marcas V0.16.3 preservadas: inicio util, fim util, mix entrada, mix saida, fim da intro para locucao.

## Como testar

1. Extrair o ZIP inteiro em uma pasta nova e curta.
2. Rodar COMPILAR_E_ABRIR_V0170.bat no Windows 11 com MSYS2/Qt6 ja instalados.
3. Conectar a saida de AR de teste fisicamente ao fone/monitor, desconectada do transmissor.
4. Com AR parado, marcar a opcao TRANSICOES NA PLAYLIST (AR ISOLADO).
5. Testar trechos: musica->vinheta->musica; GRADE->MAPA->GRADE; 12+ musicas; PAUSA; FIXO; fim de dia; arrastar item distante durante o PLAY.
6. Salvar e enviar COMPILACAO_WINDOWS_LOG.txt se a compilacao falhar. Caso toque com algum corte, informar trecho, marcadores, arquivo e horario.

## Limites importantes

Este codigo NAO foi compilado com Qt6 para Windows neste ambiente (Qt6 nao esta instalado).
Os testes automatizados em Linux cobrem so o nucleo independente de Qt; nao atestam os decoders, dispositivos ou ausencia de falhas entre MP3s.
Nao conectar ao transmissor ate finalizar validacao local e teste prolongado de saida.
O PLAY tradicional ainda fica disponivel como modo de seguranca; o fluxo novo so usa a playlist principal, sem player de laboratorio separado.
TTS, locucao gravada automatica e vinhetas-ponte virtuais ficam fora desta etapa.
