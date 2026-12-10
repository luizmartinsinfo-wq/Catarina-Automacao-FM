# CORRECAO R21Z18F - BUILD WINDOWS Qt6 - 23/11/2026

## Motivo

O log `COMPILACAO_WINDOWS_LOG(20261123-123309).txt` registrou falha do compilador GCC 16.2.0 em `src/ui/tts_shortcuts.cpp` nas linhas 116 e 117, na etapa 67/99. O metodo `TtsShortcuts::byId(const QString&, Entry&)` ocultava por nome a funcao livre `byId(const QJsonArray&, const QString&)`. O compilador entao tentou converter `QJsonArray` em `QString` e falhou.

## Mudanca aplicada

A funcao livre foi renomeada para `lookupJsonObjectById`, e os dois pontos de chamada (locutores e programas) foram atualizados. O metodo `TtsShortcuts::byId(const QString&, Entry&)` e a logica operacional de TTS, GRADE, Hora Certa, AR e MAPA nao foram alterados.

O projeto completo permanece uma copia separada da base R21Z18E. Nao sobrescrever o executavel usado no ar.

## Validacoes e limites

- Diferenca conferida: somente o arquivo `src/ui/tts_shortcuts.cpp` foi alterado em relacao ao ZIP anterior; este relatorio foi adicionado.
- Testes CTest do nucleo C++ executados neste ambiente: 75/75 aprovados (na base do pacote anterior, que nao teve o nucleo alterado).
- Validacao de integridade ZIP: aprovada.
- O ambiente aqui nao possui Qt6 nem toolchain Windows. Por isso, **nao ha garantia de que essa e a ultima falha da compilacao Qt6**.

## Compilar no Windows 11

1. Extraia o novo ZIP em **uma pasta nova**, separada da R21Z18E e da R21Z18F anterior.
2. Execute `GERAR_EXE_WINDOWS.bat` na pasta `CATARINA_R21Z18F_TTS_UNIFICADO_COMPLETO`.
3. Se surgir qualquer nova falha de compilacao, envie o novo `COMPILACAO_WINDOWS_LOG.txt` para diagnostico.
4. So teste em transmissao depois de compilar o EXE e homologar a operacao com a saida AR isolada.
