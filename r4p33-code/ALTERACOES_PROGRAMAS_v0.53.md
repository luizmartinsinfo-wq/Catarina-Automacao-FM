# Prévia de desenvolvimento — nomes dos programas na GRADE e MAPA

Executável Windows v0.53.0 gerado após autorização do Luiz Antônio Martins.

## Cadastro semanal

Em **Roteiros e grade → Programação por códigos (.TXT) → Programas por dia e
horário**, cadastre o nome, horário-base e os dias de exibição. Por exemplo:

- Programa: `Chega Mais`
- Horário-base: `14:00`
- Dias: segunda, terça, quarta, quinta e sexta

O cadastro é apenas informativo. Ele **não dispara nem altera músicas,
comerciais ou blocos**. O próximo programa aparece em um novo quadrinho no topo.

## Nome informado no Bloco de Notas

Também é possível identificar um programa diretamente na linha do TXT:

```text
14:00 HC, VHT, MUSICA, VHT, MUSICA # PROGRAMA: Chega Mais
```

O comentário após `#` não vira código de áudio. Os editores existentes
preservam o comentário quando reescrevem a linha. Funciona nos TXT da GRADE
e no MAPA. Nomes informados no TXT têm prioridade sobre o cadastro semanal
quando coincidem o dia e o horário.

## Previsão de entrada

O sexto quadrinho mostra `PRÓX. PROGRAMA`, o nome e um horário estimado.
Se o bloco comercial de `14:00` leva a grade musical a iniciar às `14:05`,
a previsão acompanha a sequência e os tempos carregados. Quando faltar duração,
existir PAUSA ou a automação estiver desligada, o sistema informa que está
mostrando somente o horário-base — ele não inventa precisão.

As 3 saídas de áudio, os decks, os botões e a lógica de execução permanecem
inalterados por esta melhoria.
