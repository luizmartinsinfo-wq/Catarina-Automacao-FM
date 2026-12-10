# CATARINA AUTOMAÇÃO FM R21Z18D — PREVISÃO ESTENDIDA E PONTUALIDADE

**Base integral da R21Z18C** com VUs, logo ajustável, Hora Certa, BG e backup/recovery.
Este pacote contém código-fonte e scripts. **NÃO inclui EXE**.

## Cadastro certo, sem duplicar telas

Em **Ajustes → Programação da Rádio → CADASTRAR PROGRAMAS E TRILHAS**, abra o programa existente (Bom Dia 87, Chega Mais etc.). Agora há um quadro **CONTROLE DE PONTUALIDADE / ABERTURA** com:

- **Acompanhar o início deste programa na Playlist**, independente para cada programa;
- **Tolerância de horário**, de 0 a 120 minutos, valor inicial 2 minutos;
- **Áudio de abertura** com botão SELECIONAR ÁUDIO para vincular a vinheta ou locução que identifica o começo real.

A vinheta é associada ao **caminho completo do arquivo** (não ao nome/título). Depois que está cadastrada no programa, o Catarina a procura em cada dia da GRADE, inclusive ao atravessar 00:00. Se não houver áudio padrão, usa o primeiro item do bloco musical cadastrado para aquela hora. Se o áudio de abertura estiver repetido na mesma data, **não adivinha**: o painel permite definir um **Marco deste dia**. A exceção por dia não altera o cadastro semanal.

Os campos novos são armazenados no JSON de Programação da Rádio junto aos demais dados, preservando os programas antigos. Se já existirem preferências da versão experimental de Pontualidade no QSettings, serão importadas quando os campos ainda não constarem do cadastro. Ao salvar o programa, o JSON passa a ser a fonte de referência (sem preferência antiga sobrescrevendo a vinheta).

## Visualização

- Indicador compacto no topo, com o **próximo programa**; clique para abrir a agenda de 12, 24, 48 ou 72 horas.
- No painel detalhado, **EDITAR PROGRAMAS / VINHETAS** abre a MESMA tela de cadastro existente.
- **Marco deste dia** continua disponível como exceção quando a vinheta aparece 2 vezes ou o programa entra por outro item.
- PAUSA, TRILHA em loop, FIXO/TXT e durações provisórias têm previsões CONDICIONAIS, nunca tratadas como certeza.
- Previsões atravessam meia-noite, usando apenas GRADE efetivamente carregada; não movem o NO AR, não cortam músicas nem alteram eventos.

## Testes

- Linux, núcleo C++ sem Qt GUI: **73/73 testes passaram**, incluindo horizonte entre datas, previsão por vários programas, vinheta única, duplicada e exceção manual do dia.
- Interface Qt6, backup e medição de áudio real devem ser **compilados e testados no Windows com AR isolado**. CMake exige Qt 6.8 ou superior para medição VU.
- O script GERAR_EXE_WINDOWS.bat compila somente se você executá-lo; NENHUM executável foi gerado nesta entrega.

**Mantenha sua versão operacional preservada até homologar R21Z18D no Windows.**
