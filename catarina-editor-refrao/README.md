# CATARINA MARCADORES

Editor de áudio **independente** do Catarina Automação FM.

## Objetivo

Testar e estabilizar a edição visual de refrão/transição sem carregar grade, MAPA,
TTS ou o motor de AR do Catarina principal.

## Recursos desta primeira versão

- Abre MP3 e WAV.
- Aceita arrastar e soltar arquivo.
- Aceita caminho do áudio por linha de comando.
- Waveform própria com zoom e scroll horizontal.
- Marcadores arrastáveis:
  - Início útil
  - Início do refrão
  - Fim do refrão
  - Início da transição
  - Final útil
- Pré-escuta CUE independente.
- Seleção de placa de áudio e volume CUE.
- Botões para ouvir início, refrão e transição/final.
- Salva no mesmo arquivo usado pelo Catarina Nativo:
  `%LOCALAPPDATA%\Catarina.Automacao.Nativo\audio-cue-profiles.json`

## Integração futura

Depois dos testes, o Catarina poderá chamar:

```
Catarina.Marcadores.exe "C:\CAMINHO\audio.mp3"
```

O CATARINA MARCADORES salva os pontos e o Catarina apenas relê o perfil.

## Segurança do desenho

A waveform é um controle isolado e só transforma segundos em coordenadas depois
de validar largura, altura e duração com `double.IsFinite`. Isso evita que
`NaN` seja enviado para coordenadas gráficas como `X1/X2`.

O player de pré-escuta é independente e não conhece a saída AR.
