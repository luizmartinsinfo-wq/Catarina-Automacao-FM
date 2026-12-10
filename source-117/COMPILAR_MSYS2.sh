#!/usr/bin/env bash
# Catarina Qt 6 R21 - compilacao local, SEM downloads ou sync do pacman.
set -Eeuo pipefail
trap 'status=$?; echo "ERRO na linha $LINENO: $BASH_COMMAND (codigo $status)" >&2' ERR
# MSYS2 aberto por PowerShell sem login nao prepara PATH automaticamente.
# Configure PATH ANTES de chamar quaisquer utilitarios (dirname, find, etc).
export MSYSTEM=MINGW64
export PATH="/mingw64/bin:/usr/bin:${PATH:-}"
# Calcular o diretorio usando apenas expansao interna do Bash.
# Funciona tambem se o caminho extraido tiver espacos ou simbolos.
script_dir="${BASH_SOURCE[0]%/*}"
if [[ "$script_dir" == "${BASH_SOURCE[0]}" ]]; then script_dir='.'; fi
cd -- "$script_dir"

# FIXC: confirma que a fonte corrigida esta realmente sendo usada.
printf '\n[1.0.3] Verificando correcao do layout do compressor...\n'
if ! /usr/bin/grep -Fq 'std::clamp(s.value(key+"style",1).toInt(),0,4));form.addRow("Perfil do compressor:",&style);' src/ui/file_visual_bed.hpp; then
  echo 'ERRO: fonte antiga ou incorreta (file_visual_bed.hpp). Extraia o ZIP 1.0.3 em uma pasta nova.' >&2
  exit 4
fi
printf '[1.0.3] Layout do compressor: correcao confirmada.\n'
if ! /usr/bin/grep -Fq 'QTemporaryDir temp(QDir(directory()).filePath("pending-XXXXXX"));' src/ui/audio_processing.hpp; then
  echo 'ERRO: correcao da publicacao WAV ausente. Extraia o ZIP 1.0.3 em uma pasta nova.' >&2
  exit 4
fi
printf '[1.0.3] Publicacao WAV: fonte corrigida confirmada.\n' 

printf '\n[1/5] Verificando as ferramentas ja instaladas (SEM INTERNET)...\n'
# Nunca executar pacman -Sy/-S nesta compilacao: a rede nao deve bloquear um Qt ja instalado.
missing=()
for exe in /mingw64/bin/g++.exe /mingw64/bin/cmake.exe /mingw64/bin/ninja.exe /mingw64/bin/ctest.exe; do
  if [[ ! -f "$exe" ]]; then missing+=("$exe"); fi
done
for lib in /mingw64/bin/Qt6Core.dll /mingw64/bin/Qt6Widgets.dll /mingw64/bin/Qt6Multimedia.dll /mingw64/bin/Qt6Network.dll /mingw64/bin/Qt6Concurrent.dll; do
  if [[ ! -f "$lib" ]]; then missing+=("$lib"); fi
done
if (( ${#missing[@]} > 0 )); then
  echo 'FALTAM ferramentas ou DLLs no MSYS2. Nenhum download automatico foi tentado:' >&2
  printf '  %s\n' "${missing[@]}" >&2
  echo 'Execute INSTALAR_DEPENDENCIAS_SE_FALTAR.bat somente se necessario.' >&2
  exit 3
fi
printf 'C++: %s\n' "$(/mingw64/bin/g++ --version | head -n 1)"
printf 'CMake: %s\n' "$(/mingw64/bin/cmake --version | head -n 1)"

printf '\n[2/5] Preparando build incremental sem alterar o relogio do PC...\n'
# Pasta de compilacao exclusiva para esta versao; nao afeta programas existentes.
# Cache INDEPENDENTE por copia fisica do pacote: o caminho de origem e
# convertido em um hash deterministico, evitando qualquer conflito com o
# CMakeCache da R19 antiga ou de outra pasta extraida.
# Uma mesma pasta mantem build incremental; outra pasta usa outro cache.
SOURCE_DIR="$(pwd -P)"
SOURCE_HASH="$(printf '%s' "$SOURCE_DIR" | /usr/bin/sha256sum)"
SOURCE_HASH="${SOURCE_HASH%% *}"
BUILD_DIR="/c/CATBUILD/R21Z18F_${SOURCE_HASH:0:12}"
/usr/bin/mkdir -p -- "$BUILD_DIR"
printf 'Fonte: %s\n' "$SOURCE_DIR"
printf 'Cache desta copia: %s\n' "$BUILD_DIR"

# Na PRIMEIRA compilacao, normalizar timestamps do ZIP para evitar o Ninja
# reiniciando o CMake 100 vezes se os arquivos extraidos estiverem no futuro.
# Nas compilacoes seguintes, manter o cache e recompilar apenas o modificado.
if [[ ! -f "$BUILD_DIR/build.ninja" ]]; then
  /usr/bin/touch CMakeLists.txt
  /usr/bin/find src tests -type f -exec /usr/bin/touch {} +
fi
# Cada copia possui cache separado. Nunca toca no cache da R18 ou R19 anterior.

printf '\n[3/5] Compilando interface C++/Qt6 em modo Release...\n'
/mingw64/bin/cmake -S . -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCATARINA_BUILD_GUI=ON
/mingw64/bin/cmake --build "$BUILD_DIR" --target CatarinaAutomacaoFM CatarinaSupervisor CatarinaRestaurador catarina_backup_r21z18_tests catarina_voice_hour_r21z18b_tests catarina_fixed_projection_105_tests catarina_long_horizon_r21z18d_tests catarina_punctuality_r21z18d_tests catarina_opening_audio_r21z18d_tests catarina_acervo_rev6122_tests catarina_snapshot_rev6123_tests catarina_playlist_performance_rev6124_tests catarina_vinhetas_rev6125_tests catarina_vinhetas_rev6126_tests catarina_vinhetas_mapa_rev6127_tests catarina_timeline_cache_rev6130_tests catarina_air_route_rev6131_tests catarina_performance_rev6132_tests catarina_daily_repository_rev6133_tests catarina_rev6134_blocks_tests catarina_smart_music_rev6138_tests catarina_latest_write_rev6139_tests catarina_legacy_mirror_rev6139_tests catarina_rolling_equivalence_rev6140_tests catarina_air_seek_rev61313_tests catarina_refrain_range_rev61314_tests catarina_marker_wave_rev61314a_tests catarina_refrain_suggestion_tests catarina_refrain_fade_rev616_tests catarina_stamp_mix_rev617_tests catarina_stamp_cache_rev617a_tests catarina_registered_v08_tests catarina_tts_refrain_rev6141_tests catarina_local_delete_rev6141_tests catarina_day_preparation_rev6144_tests catarina_parallel_day_rev6145_tests catarina_file_volume_rev6146b_tests catarina_streaming_rev612_tests catarina_live_fx_rev148 catarina_speech_rev148 catarina_audio_properties_rev149b_tests catarina_fixo_flex_rev6149d_tests catarina_aviso_fixo_rev6149e_tests catarina_fixo_fade_rev6149f_tests catarina_release101_tests catarina_release102_tests catarina_release103_code_edit_tests catarina_ausentes_tempo_101_tests catarina_centralizar_v096_tests catarina_rolling_view_r4_tests catarina_hora_certa_r21z_tests catarina_direct_v09_tests catarina_txt_reader_tests catarina_staging_v07_tests catarina_rodizio_v091_tests --parallel 4

printf '\n[4/5] Conferindo o EXE; testes completos do motor foram validados na origem...\n'
/usr/bin/test -s "$BUILD_DIR/CatarinaAutomacaoFM.exe"
/usr/bin/test -s "$BUILD_DIR/CatarinaSupervisor.exe"
/usr/bin/test -s "$BUILD_DIR/CatarinaRestaurador.exe"

printf '\n[5/5] Testando backup REAL antes de publicar qualquer EXE...\n'
/mingw64/bin/ctest.exe --test-dir "$BUILD_DIR" -R "Release103CodeEditStaged|Release102GroupsNativeClock|AusentesTempo101|CentralizarV096|JanelaMovel24hR4|HoraCertaSemFraseR21Z|Release101DefaultsMissingLegacy|CargaDiretaV09|GradeMapaTxtReader|GradeMapaStagingV07|RodizioComercialV091|FixoFlexRev6149D|AvisoFixoRev6149E|FixoFadeRev6149F|AudioPropertiesRev149B|StreamingRev612|StreamingFxRev148|SpeechProtectionRev148|BackupDadosSemAudioR21Z18|MixGlobalLocucoesHoraCertaR21Z18B|PrevisaoFixo105|PrevisaoEstendidaR21Z18D|PontualidadeProgramasR21Z18D|AberturaProgramasR21Z18D|AcervoLivreRev6122|CatalogSnapshotRev6123|PlaylistPerformanceRev6124|VinhetasVinculosRev6125|VinhetasRecadastradasRev6126|VinhetasMapaRev6127|TimelineCacheRev6130|AirRouteRev6131|PerformanceMonitorRev6132|DailyRepositoryRev6133|BlocksAndPreparedFutureRev6134|SmartMusicAndBlockCacheRev6138|LatestWriteQueueRev6139|LegacyMirrorRev6139|RollingViewEquivalenceRev6140|TtsRefrainRev6141|LocalDeleteRev6141|DayPreparationRev6144|ParallelDayRev6145|FileVolumeRev6146B|CadastroManualPastasV08|AirSeekRev61313|RefrainRangeRev61314|MarkerWaveRev61314A|SugestaoRefraoRev615|FadeRefraoRev616|CarimboMixRev617|CarimboCacheRev617A" --output-on-failure
printf 'TESTE DE BACKUP APROVADO. Preparando os executaveis...\n'
/usr/bin/mkdir -p dist
/usr/bin/cp -f "$BUILD_DIR/CatarinaAutomacaoFM.exe" dist/CatarinaAutomacaoFM.exe
/usr/bin/cp -f "$BUILD_DIR/CatarinaSupervisor.exe" dist/CatarinaSupervisor.exe
/usr/bin/cp -f "$BUILD_DIR/CatarinaRestaurador.exe" dist/CatarinaRestaurador.exe
/usr/bin/test -s dist/CatarinaAutomacaoFM.exe
printf '\nEXE compilado: dist/CatarinaAutomacaoFM.exe\n'
