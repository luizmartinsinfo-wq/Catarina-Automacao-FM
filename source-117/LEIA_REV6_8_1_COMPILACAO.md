# REV6.8.1 - Correção de compilação

Base: REV6.8 original, sem alterações funcionais de áudio.

Erro do log Windows de 24/11/2026: src/ui/tts_production/tts_production.cpp, linha 1685.
`auto* selectedPerson=std::make_shared<QString>();` foi substituído por `auto selectedPerson=std::make_shared<QString>();`. O shared_ptr é capturado por valor pelas lambdas existentes.

Para testar, extraia em uma pasta nova e rode GERAR_EXE_WINDOWS.bat. O executável identificado será CatarinaFM_R21Z18F_REV6_8_1_TTS_VOZ_TRILHA_HORA.exe.

Alternativa incremental: na própria pasta REV6.8 já compilada parcialmente, faça apenas a alteração de uma linha indicada acima e rode o mesmo BAT. Isso permite reaproveitar o cache, se estiver intacto.

Não apague o JSON TTS ou as chaves API. Não foi feita compilação Qt6/Windows neste ambiente.
