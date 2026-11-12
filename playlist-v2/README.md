# Catarina Playlist Core V2 — desenvolvimento isolado

Esta pasta pertence à ramificação `rewrite/playlist-core-v2` e **não substitui**
a 8.5.6. Preserva o visual e todos os módulos que já funcionam no Catarina.

A implementação começa pelo armazenamento transacional de uma única playlist,
com identidade por GUID, sincronização segura entre Estúdio, Catarina Grade e
Catarina Mapa, controles para blocos vazios, PAUSAS e conflitos de TXT.

No Windows com .NET 10 instalado:

```powershell
dotnet run --project playlist-v2/tests/PlaylistCoreV2.Acceptance/PlaylistCoreV2.Acceptance.csproj -c Release
```

Os testes têm que produzir `PLAYLIST_CORE_V2_ACCEPTANCE_OK`. Verificar também a
execução do GitHub Actions e a preservação de arquivos originais.

**Ainda não existe integração com a interface e o player.** É intencional:
validaremos separadamente as transações antes de trocar o núcleo antigo.
Detalhes em `docs/ARQUITETURA-E-CRITERIOS-DE-ACEITACAO.md`.