# CATARINA AUTOMACAO FM — R21Z18B MIXAGEM GLOBAL LOCUCOES E HORA CERTA

## Alteracoes

- Corrige a passagem da HORA CERTA para musica ou vinheta em continuidade: MIX SAIDA individual prevalece; caso nao exista, usa o tempo global HORA CERTA (padrao 2.0 s).
- A voz FR/HORA/MIN nao e sobreposta por padrao para evitar misturar palavras e numeros; marcadores individuais continuam disponiveis.
- Entrada de musica/vinheta adjacente em outro bloco MUSICAL do mesmo dia e permitida quando nao for FIXO. Nunca atravessa MAPA/comercial, PAUSA, TXT ou bloco FIXO.
- Ajustes -> MIXAGEM: abas LOCUCOES (padrao 1.8s; faixa 0-30s) e HORA CERTA (padrao 2.0s; faixa 0-30s) em segundos ANTES do final util da locucao/ultimo MIN. O perfil de categoria nao controla o BG nem o ducking.
- LOCUCOES aplica-se a TTS/A-B e gravacoes reconhecidas no Acervo ou na pasta registrada como Locucoes. Override individual por ID e marcadores MIX SAIDA/MIX ENTRADA continuam prioritarios.
- Configuracoes antigas da mixagem_global_v1.json (schema 1/2) sao lidas sem exigir campos novos; arquivo original nao e alterado ate o operador clicar SALVAR.
- A R21Z18A continua intacta, com backup sem MP3/WAV, restaurador e Supervisor preservados. As versoes anteriores nao sao alteradas.

## Compilacao / seguranca

Codigo-fonte completo, NAO contem executavel distribuido. GERAR_EXE_WINDOWS.bat compila no Windows MSYS2/Qt6 depois dos testes de backup. Execute somente em ambiente de teste com o AR fisicamente isolado. Verifique a mixagem auditivamente em musica com vocal e na passagem com FIXO.

Testes locais: nucleo de mixagem e regressao; GUI e reproducoes no Windows Qt6 dependem de teste no computador da radio. Nao substituir a versao operacional ate validar.

## Observacao sobre arquivo de dados

O Restaurador R21Z18B agora aponta para o mesmo namespace QStandardPaths da R21Z18B (nao para a pasta da R21Z18 original). A aplicacao nova copia configuracoes/grade apenas de versoes anteriores que estejam presentes e validas. A R21Z18B nao regrava o backup das versoes antigas.

## Limitacao

Os testes do nucleo nao substituem a verificacao auditiva do encaixe no Windows. O volume integral da musica na sobreposicao segue o mecanismo R21C; use o ajuste global com cuidado para nao mascarar a voz falada.
