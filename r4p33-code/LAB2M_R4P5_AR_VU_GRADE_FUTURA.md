# Catarina Automação FM 1.13.20-LAB-2M-R4P5

Esta atualização parte da R4P4, que permanece intacta. É uma entrega de **código-fonte**, não de executável.

## 1. Mesa de áudio: AR em vez de GERAL · OFICIAL

- **AR** é o mestre de tudo que é reproduzido pela placa configurada como OFICIAL/AR. Isso inclui a GRADE e também BOTÕES e PRÉ-ESCUTA caso sejam encaminhados à mesma placa.
- BOTÕES e PRÉ-ESCUTA configurados em **outras placas** não são silenciados nem têm o volume reduzido pelo fader AR.
- GRADE, BOTÕES, PRÉ-ESCUTA, VOZ/TTS e TRILHA mantêm seus faders e MUTE independentes.
- **VUs individuais medem o sinal antes do fader AR** e continuam mostrando atividade quando AR está em MUTE. Em WASAPI, o motor agora fornece RMS do áudio antes do ganho de saída e RMS do áudio efetivamente enviado à placa.
- O **VU superior** acompanha o que é enviado à placa OFICIAL/AR, depois do volume mestre. Quando duas sessões WASAPI nativas usam a mesma placa, o medidor combina a energia RMS das sessões para apresentar uma estimativa visual do sinal conjunto; não captura o loopback físico nem mistura/transmite áudio adicional.
- Os volumes já salvos continuam no mesmo formato, sem migração destrutiva.

### Exemplo

GRADE e BOTÕES na placa AR; fone de PRÉ-ESCUTA em outra placa:

1. Colocar AR em MUTE silencia a GRADE e o botão destinados ao ar.
2. Os VUs individuais da GRADE e dos BOTÕES continuam indicando o áudio tocando.
3. O VU superior cai, porque a saída AR ficou silenciosa.
4. A PRÉ-ESCUTA continua audível no fone independente.

## 2. GRADE futura

- Linhas de áudios de **horários futuros da GRADE** podem ser arrastadas para reorganizar a ordem **dentro do mesmo bloco**.
- Cada linha futura apresenta um botão × para remover o código daquele horário; **Delete** remove o item selecionado.
- Antes de excluir ou mover, o aplicativo pede confirmação. O editor existente salva o TXT com backup automático; áudios físicos do acervo não são excluídos.
- Quando o TXT é um modelo semanal compartilhado (ex.: SEGUNDA.txt), o aviso explica que a edição vale para as datas que usam esse modelo.
- A edição comercial do **MAPA** continua reservada ao Catarina MAPA. Os blocos já executados ou desativados não aceitam essas ações diretas.

## Verificação e limites

- 48 testes JavaScript aprovados com `node --test *.test.cjs`; novos testes cobrem o VU da placa AR e os controles da GRADE futura.
- Teste Go de PCM antes/depois do MUTE incluído, porém não executado neste ambiente porque o compilador Go não está instalado.
- O roteamento real em Windows, especialmente configurações híbridas WASAPI/WebAudio e o VU de várias sessões na mesma placa, precisa de uma validação em equipamento real antes de chamar a versão de estável para uso no ar.
- **Não foi gerado EXE nem instalador.**
