cmake_minimum_required(VERSION 3.21)
project(CatarinaAutomacaoFM VERSION 1.0.17 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(catarina_core STATIC src/core/timeline.cpp src/core/fixed_schedule.cpp src/core/fixed_indicator.cpp src/core/centralizar.cpp src/core/drop_position.cpp src/core/audio_markers.cpp src/core/marker_timing.cpp src/core/audio_clock.cpp src/core/moon_phase.cpp src/core/mix_policy.cpp src/core/mix_engine.cpp src/core/grade_mix_preview.cpp src/core/playlist_mix_lab.cpp src/core/manual_transition.cpp src/core/operational_window.cpp src/core/playlist_slice.cpp src/core/playlist_rolling_view.cpp src/core/playlist_forecast.cpp src/core/programacao_export.cpp src/core/legacy_txt_plan.cpp src/core/audio_catalog.cpp src/core/hora_certa.cpp src/core/registered_folders.cpp src/core/plan_staging.cpp src/core/direct_txt_plan.cpp src/core/daily_contract.cpp src/core/radio_programs.cpp src/core/recovery_policy.cpp
    src/core/forecast_long_horizon.cpp src/core/forecast_timeline_adapter.cpp
    src/core/program_punctuality.cpp)
target_include_directories(catarina_core PUBLIC src/core)

add_executable(catarina_tts_identity_tests tests/tts_identity_test.cpp)
target_include_directories(catarina_tts_identity_tests PRIVATE src/core)
add_test(NAME CodigosTtsGradeR21Z18F COMMAND catarina_tts_identity_tests)
# REV6.8: processamento de voz TTS 100% offline, sem Qt.
add_executable(catarina_tts_voz_fx_tests tests/tts_voice_fx_test.cpp)
target_include_directories(catarina_tts_voz_fx_tests PRIVATE src/core)
add_test(NAME TtsVozProcessamentoRev68 COMMAND catarina_tts_voz_fx_tests)

add_executable(catarina_tts_validade_tests tests/tts_content_policy_test.cpp)
target_include_directories(catarina_tts_validade_tests PRIVATE src/core)
add_test(NAME ValidadeDiariaTtsR21Z18FRev2 COMMAND catarina_tts_validade_tests)

enable_testing()
add_executable(catarina_streaming_rev612_tests tests/streaming_rev612_tests.cpp)
target_link_libraries(catarina_streaming_rev612_tests PRIVATE catarina_core)
add_test(NAME StreamingRev612 COMMAND catarina_streaming_rev612_tests)
add_executable(catarina_live_fx_rev148 tests/live_stream_fx_test.cpp)
target_include_directories(catarina_live_fx_rev148 PRIVATE src/core)
add_test(NAME StreamingFxRev148 COMMAND catarina_live_fx_rev148)
add_executable(catarina_speech_rev148 tests/speech_protection_rev148.cpp)
target_link_libraries(catarina_speech_rev148 PRIVATE catarina_core)
add_test(NAME SpeechProtectionRev148 COMMAND catarina_speech_rev148)
# The streaming and speech regression checks use assert; retain them in Release.
if(MSVC)
    target_compile_options(catarina_streaming_rev612_tests PRIVATE /UNDEBUG)
    target_compile_options(catarina_speech_rev148 PRIVATE /UNDEBUG)
else()
    target_compile_options(catarina_streaming_rev612_tests PRIVATE -UNDEBUG)
    target_compile_options(catarina_speech_rev148 PRIVATE -UNDEBUG)
endif()
add_executable(catarina_moon_phase_tests tests/moon_phase_tests.cpp)
target_link_libraries(catarina_moon_phase_tests PRIVATE catarina_core)
add_test(NAME MoonPhaseOffline COMMAND catarina_moon_phase_tests)
add_executable(catarina_timeline_tests tests/timeline_tests.cpp)
target_link_libraries(catarina_timeline_tests PRIVATE catarina_core)
add_test(NAME TimelineCore COMMAND catarina_timeline_tests)
add_executable(catarina_queue_v03_tests tests/queue_v03_tests.cpp)
target_link_libraries(catarina_queue_v03_tests PRIVATE catarina_core)
add_test(NAME QueueV03 COMMAND catarina_queue_v03_tests)
add_executable(catarina_playlist_v04_tests tests/playlist_v04_tests.cpp)
target_link_libraries(catarina_playlist_v04_tests PRIVATE catarina_core)
add_test(NAME PlaylistV04 COMMAND catarina_playlist_v04_tests)
add_executable(catarina_txt_reader_tests tests/txt_reader_tests.cpp)
target_link_libraries(catarina_txt_reader_tests PRIVATE catarina_core)
add_test(NAME GradeMapaTxtReader COMMAND catarina_txt_reader_tests)
add_executable(catarina_acervo_v06_tests tests/acervo_v06_tests.cpp)
target_link_libraries(catarina_acervo_v06_tests PRIVATE catarina_core)
add_test(NAME AcervoV06 COMMAND catarina_acervo_v06_tests)

add_executable(catarina_staging_v07_tests tests/staging_v07_tests.cpp)
target_link_libraries(catarina_staging_v07_tests PRIVATE catarina_core)
add_test(NAME GradeMapaStagingV07 COMMAND catarina_staging_v07_tests)
add_executable(catarina_registered_v08_tests tests/registered_folders_v08_tests.cpp)
target_link_libraries(catarina_registered_v08_tests PRIVATE catarina_core)
add_test(NAME CadastroManualPastasV08 COMMAND catarina_registered_v08_tests)
add_executable(catarina_direct_v09_tests tests/direct_txt_plan_v09_tests.cpp)
target_link_libraries(catarina_direct_v09_tests PRIVATE catarina_core)
add_test(NAME CargaDiretaV09 COMMAND catarina_direct_v09_tests)

add_executable(catarina_rodizio_v091_tests tests/commercial_rotation_v091_tests.cpp)
target_link_libraries(catarina_rodizio_v091_tests PRIVATE catarina_core)
add_test(NAME RodizioComercialV091 COMMAND catarina_rodizio_v091_tests)

# R21Z18F: TTS V6.5 integrado; AR e producao TTS em um unico executavel.
option(CATARINA_BUILD_GUI "Compilar interface Qt Widgets/Multimedia" ON)
if(CATARINA_BUILD_GUI)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Multimedia Network Concurrent)
    qt_standard_project_setup()
    qt_add_executable(CatarinaAutomacaoFM
        src/ui/main.cpp
        src/ui/audio_route_names.hpp
        src/ui/mixstore.hpp
        src/ui/mixstore.cpp
        src/ui/mixdialog.hpp
        src/ui/mixdialog.cpp
        src/ui/mixpreview.hpp
        src/ui/mixpreview.cpp
        src/ui/playlistmixlabdialog.hpp
        src/ui/playlistmixlabdialog.cpp
        src/ui/airmixsession.hpp
        src/ui/airmixsession.cpp
        src/ui/programacaodialog.hpp
        src/ui/programacaodialog.cpp
        src/ui/punctuality_qt_bridge.cpp
        src/ui/punctuality_qt_bridge.hpp
        src/ui/punctuality_panel.cpp
        src/ui/punctuality_panel.hpp
        src/ui/stream_sources.hpp
        src/ui/live_stream_session.hpp
        src/ui/speech_protection.hpp
        src/core/live_stream_fx.hpp
        src/ui/file_visual_bed.hpp
        src/ui/programbackground.hpp
        src/ui/programbackground.cpp
        src/ui/markerdialog.hpp
        src/ui/markerdialog.cpp
        src/ui/markerstore.hpp
        src/ui/markerstore.cpp
        src/ui/fixojournal.cpp
        src/ui/fixojournal.hpp
        src/ui/mainwindow.hpp
        src/ui/performance_monitor_dialog.hpp
        src/ui/performance_monitor_dialog.cpp
        src/ui/dailyrepository.hpp
        src/ui/dailyrepository.cpp
        src/ui/legacy_mirror_writer.cpp
        src/ui/legacy_mirror_writer.hpp
        src/ui/mainwindow.cpp
        src/ui/useraccess.hpp
        src/ui/useraccess.cpp
        src/ui/backupmanager.hpp
        src/ui/backupmanager.cpp
        src/ui/quickboard.hpp
        src/ui/studiocommandbar.hpp
        src/ui/quickboard.cpp
        src/ui/tts_shortcuts.hpp
        src/ui/tts_shortcuts.cpp
        src/ui/tts_worker.hpp
        src/ui/tts_worker.cpp
        src/ui/tts_production/tts_integrated.hpp
        src/ui/tts_production/tts_production.cpp
        src/ui/tts_production/batch_tts.cpp
        src/ui/tts_production/batch_tts.h
        src/ui/tts_production/audiomixer.cpp
        src/ui/tts_production/audiomixer.h
        src/ui/tts_production/waveform.cpp
        src/ui/tts_production/waveform.h
        src/ui/tts_production/horacerta.h
        src/ui/tts_production/horacerta_panel.h
        src/ui/tts_production/interpretacao.h
        src/ui/studiowaveform.hpp
        src/ui/studiowaveform.cpp
        src/ui/studioweather.hpp
        src/ui/studioweather.cpp
        src/ui/leituradialog.hpp
        src/ui/leituradialog.cpp
        src/ui/playlisttable.cpp
        src/ui/playlisttable.hpp
        src/ui/txtpreviewdialog.cpp
        src/ui/txtpreviewdialog.hpp
        src/ui/acervodialog.cpp
        src/ui/acervodialog.hpp
        src/ui/library_groups.hpp
        src/ui/librarypanel.hpp
        src/ui/librarypanel.cpp
    )
    # Banco de 24 icones premium local: PNG embutido no EXE, fonte SVG distribuida.
    file(GLOB CATARINA_ICON_PNGS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/*.png")
    qt_add_resources(CatarinaAutomacaoFM "catarina_icons_r21"
        PREFIX "/icons"
        BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons"
        FILES ${CATARINA_ICON_PNGS}
    )
    target_link_libraries(CatarinaAutomacaoFM PRIVATE Qt6::Widgets Qt6::Multimedia Qt6::Network Qt6::Concurrent catarina_core)
    if(WIN32)
        enable_language(RC)
        target_sources(CatarinaAutomacaoFM PRIVATE assets/catarina_app.rc)
        set_source_files_properties(assets/catarina_app.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/catarina_app.ico")
        target_include_directories(CatarinaAutomacaoFM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/assets")
        target_link_libraries(CatarinaAutomacaoFM PRIVATE advapi32 psapi shell32 user32)
    endif()
    if(MSVC)
        target_compile_options(CatarinaAutomacaoFM PRIVATE /Zc:__cplusplus /utf-8)
    endif()
    set_target_properties(CatarinaAutomacaoFM PROPERTIES WIN32_EXECUTABLE ON)
endif()

# Teste isolado de codigo ausente, comercial fixado e continuidade da sequencia.
add_executable(catarina_audio_ausente_v092_tests tests/audio_ausente_v092_tests.cpp)
target_link_libraries(catarina_audio_ausente_v092_tests PRIVATE catarina_core)
add_test(NAME AudioAusenteV092 COMMAND catarina_audio_ausente_v092_tests)

# Sincronizacao externa transacional: blocos futuros sem edicao manual.
add_executable(catarina_sync_v093_tests tests/sync_anti_fantasma_v093_tests.cpp)
target_link_libraries(catarina_sync_v093_tests PRIVATE catarina_core)
add_test(NAME SyncAntiFantasmaV093 COMMAND catarina_sync_v093_tests)

# Programacao por data: regeneracao integral apenas de dias futuros.
add_executable(catarina_diaria_v094_tests tests/programacao_diaria_v094_tests.cpp)
target_link_libraries(catarina_diaria_v094_tests PRIVATE catarina_core)
add_test(NAME ProgramacaoDiariaV094 COMMAND catarina_diaria_v094_tests)

# Contrato por data e exclusoes preservadas para futuro Maker.
add_executable(catarina_daily_contract_v095_tests tests/daily_contract_v095_tests.cpp)
target_link_libraries(catarina_daily_contract_v095_tests PRIVATE catarina_core)
add_test(NAME ContratoDiarioV095 COMMAND catarina_daily_contract_v095_tests)

# Centralizar visual: somente scroll, nunca altera a timeline nem o audio.
add_executable(catarina_centralizar_v096_tests tests/centralizar_v096_tests.cpp)
target_link_libraries(catarina_centralizar_v096_tests PRIVATE catarina_core)
add_test(NAME CentralizarV096 COMMAND catarina_centralizar_v096_tests)

# FIXO (!) - hora exata, persistencia de metadata e salto apenas para frente.
add_executable(catarina_fixo_v097_tests tests/fixo_v097_tests.cpp)
target_link_libraries(catarina_fixo_v097_tests PRIVATE catarina_core)
add_test(NAME FixoV097 COMMAND catarina_fixo_v097_tests)

# Indicador somente visual, independente do disparo FIXO e do motor de audio.
add_executable(catarina_indicador_v098_tests tests/indicador_fixo_v098_tests.cpp)
target_link_libraries(catarina_indicador_v098_tests PRIVATE catarina_core)
add_test(NAME IndicadorFixoV098 COMMAND catarina_indicador_v098_tests)

# V0.9.9: slot consumido nao pode disparar de novo; mesma hora MAPA/GRADE.
add_executable(catarina_guard_v099_tests tests/fixo_guard_v099_tests.cpp)
target_link_libraries(catarina_guard_v099_tests PRIVATE catarina_core)
add_test(NAME FixoGuardV099 COMMAND catarina_guard_v099_tests)

# QtCore real: persistencia atomica, reinicio, arquivo invalido e duplicidade.
if(CATARINA_BUILD_GUI)
    add_executable(catarina_fixo_journal_qt_v099_tests
        tests/fixo_journal_v099_qt_tests.cpp src/ui/fixojournal.cpp)
    target_include_directories(catarina_fixo_journal_qt_v099_tests PRIVATE src/ui)
    target_link_libraries(catarina_fixo_journal_qt_v099_tests PRIVATE Qt6::Core)
    add_test(NAME FixoJournalQtV099 COMMAND catarina_fixo_journal_qt_v099_tests)
endif()

# V0.10: resolver posicao de DnD por ID, nunca por indice da playlist.
add_executable(catarina_drop_v010_tests tests/drop_position_v010_tests.cpp)
target_link_libraries(catarina_drop_v010_tests PRIVATE catarina_core)
add_test(NAME DragDropSeguroV010 COMMAND catarina_drop_v010_tests)

# V0.10: contrato conservador de marcadores, ainda sem atuar no motor AR.
add_executable(catarina_markers_v010_tests tests/audio_markers_v010_tests.cpp)
target_link_libraries(catarina_markers_v010_tests PRIVATE catarina_core)
add_test(NAME MarcadoresContratoV010 COMMAND catarina_markers_v010_tests)

# Editor de marcadores: teste real de JSON atomico, arquivo corrompido e IDs estaveis.
if(CATARINA_BUILD_GUI)
    add_executable(catarina_marker_store_v011_tests
        tests/markerstore_v011_qt_tests.cpp src/ui/markerstore.cpp)
    target_include_directories(catarina_marker_store_v011_tests PRIVATE src/ui)
    target_link_libraries(catarina_marker_store_v011_tests PRIVATE Qt6::Core catarina_core)
    add_test(NAME MarkerStoreQtV011 COMMAND catarina_marker_store_v011_tests)
endif()

# V0.12: perfis globais por categoria e override por ID permanente.
add_executable(catarina_mix_policy_v012_tests tests/mix_policy_v012_tests.cpp)
target_link_libraries(catarina_mix_policy_v012_tests PRIVATE catarina_core)
add_test(NAME MixPolicyV012 COMMAND catarina_mix_policy_v012_tests)
if(CATARINA_BUILD_GUI)
    add_executable(catarina_mix_store_v012_tests
        tests/mixstore_v012_qt_tests.cpp src/ui/mixstore.cpp)
    target_include_directories(catarina_mix_store_v012_tests PRIVATE src/ui)
    target_link_libraries(catarina_mix_store_v012_tests PRIVATE Qt6::Core catarina_core)
    add_test(NAME MixStoreQtV012 COMMAND catarina_mix_store_v012_tests)
endif()

# V0.13: matematica dos 2/3 decks em laboratorio, independentemente da GUI.
add_executable(catarina_mix_engine_v013_tests tests/mix_engine_v013_tests.cpp)
target_link_libraries(catarina_mix_engine_v013_tests PRIVATE catarina_core)
add_test(NAME MixEngineRealPreviewV013 COMMAND catarina_mix_engine_v013_tests)

# V0.13.1: placa compartilhada permitida somente com AR pausado/parado + consentimento.
add_executable(catarina_mix_preview_safety_v0131_tests tests/mix_preview_safety_v0131_tests.cpp)
target_link_libraries(catarina_mix_preview_safety_v0131_tests PRIVATE catarina_core)
add_test(NAME MixPreviewSaidaProtegidaV0131 COMMAND catarina_mix_preview_safety_v0131_tests)

# V0.13.2: vinheta-ponte 100% por deck, sem ducking nem normalizacao.
# O modo antigo continua testado e disponivel para crossfade de duas musicas.
add_executable(catarina_mix_full_v0132_tests tests/mix_full_volume_v0132_tests.cpp)
target_link_libraries(catarina_mix_full_v0132_tests PRIVATE catarina_core)
add_test(NAME MixPonteVolume100V0132 COMMAND catarina_mix_full_v0132_tests)

# V0.14.0: pre-escuta da sequencia real de um bloco, por IDs da timeline.
# Regra de seguranca: nunca atravessar FIXO, PAUSA, MAPA nem editar o player AR.
add_executable(catarina_grade_mix_preview_v014_tests tests/grade_mix_preview_v014_tests.cpp)
target_link_libraries(catarina_grade_mix_preview_v014_tests PRIVATE catarina_core)
add_test(NAME GradeMixPreviewV014 COMMAND catarina_grade_mix_preview_v014_tests)

# V0.15: calculo automatico de um trecho real da playlist, nunca altera o AR.
add_executable(catarina_playlist_mix_v015_tests tests/playlist_mix_lab_v015_tests.cpp)
target_link_libraries(catarina_playlist_mix_v015_tests PRIVATE catarina_core)
add_test(NAME PlaylistMixadaLaboratorioV015 COMMAND catarina_playlist_mix_v015_tests)

# V0.16: PLAY principal (LAB), sem saltar bloco FIXO e sem converter vinheta comum em ponte.
add_executable(catarina_air_play_v016_tests tests/mixagem_play_principal_v016_tests.cpp)
target_link_libraries(catarina_air_play_v016_tests PRIVATE catarina_core)
add_test(NAME MixagemNoPlayPrincipalV016 COMMAND catarina_air_play_v016_tests)

add_executable(catarina_marker_timing_v0162_tests tests/marker_timing_v0162_tests.cpp)
target_link_libraries(catarina_marker_timing_v0162_tests PRIVATE catarina_core)
add_test(NAME TemposMarcadoresGradeV0162 COMMAND catarina_marker_timing_v0162_tests)

# V0.16.3: entrada, saida e fim de intro sem cortar a voz; testes Release reais.
add_executable(catarina_intro_mix_v0163_tests tests/intro_mix_v0163_tests.cpp)
target_link_libraries(catarina_intro_mix_v0163_tests PRIVATE catarina_core)
add_test(NAME IntroducaoMixEntradaSaidaV0163 COMMAND catarina_intro_mix_v0163_tests)

# Sequencia operacional continua: blocos musicais/comerciais, PAUSA/FIXO e guarda de decks.
add_executable(catarina_operational_window_v017_tests tests/operational_window_v017_tests.cpp)
target_link_libraries(catarina_operational_window_v017_tests PRIVATE catarina_core)
add_test(NAME PlaylistOperacionalContinuaV017 COMMAND catarina_operational_window_v017_tests)

# R2: musical transitions across GRADE blocks, commercial/vinheta remain dry.
add_executable(catarina_crossfade_r2_tests tests/crossfade_blocks_r2_tests.cpp)
target_link_libraries(catarina_crossfade_r2_tests PRIVATE catarina_core)
add_test(NAME CrossfadeEntreBlocosR2 COMMAND catarina_crossfade_r2_tests)

# V0.17.0-R3: janela visual do dia (6 historicos e proximos itens por demanda).
add_executable(catarina_playlist_slice_r3_tests tests/playlist_slice_v017r3_tests.cpp)
target_link_libraries(catarina_playlist_slice_r3_tests PRIVATE catarina_core)
add_test(NAME Playlist24hVisualR3 COMMAND catarina_playlist_slice_r3_tests)

# R4: janela visual rolante, 25 anteriores e horas futuras sob demanda.
add_executable(catarina_rolling_view_r4_tests tests/playlist_rolling_view_r4_tests.cpp)
target_link_libraries(catarina_rolling_view_r4_tests PRIVATE catarina_core)
add_test(NAME JanelaMovel24hR4 COMMAND catarina_rolling_view_r4_tests)

# R5: TXT automatico por data da programacao carregada (nao relatorio do AR).
add_executable(catarina_programacao_txt_r5_tests tests/programacao_txt_r5_tests.cpp)
target_link_libraries(catarina_programacao_txt_r5_tests PRIVATE catarina_core)
add_test(NAME ComprovacaoProgramacaoR5 COMMAND catarina_programacao_txt_r5_tests)

# R8: janela curta de decks para permitir editar itens futuros durante crossfade.
add_executable(catarina_live_edits_r8_tests tests/live_edit_r8_tests.cpp)
target_link_libraries(catarina_live_edits_r8_tests PRIVATE catarina_core)
add_test(NAME EdicaoFuturaSemPararR8 COMMAND catarina_live_edits_r8_tests)

# R9 - relogio de posicao real, preservando o corte final util e mix global.
add_executable(catarina_audio_clock_r9_tests tests/audio_clock_r9_tests.cpp)
target_link_libraries(catarina_audio_clock_r9_tests PRIVATE catarina_core)
add_test(NAME RelogioAudioCrossfadeR9 COMMAND catarina_audio_clock_r9_tests)

# R10 - VINHETA PROGRAMADA, ENCAIXE SECO (sem fade), marcadores e MAPA seguro.
add_executable(catarina_encaixe_r10_tests tests/encaixe_seco_r10_tests.cpp)
target_link_libraries(catarina_encaixe_r10_tests PRIVATE catarina_core)
add_test(NAME EncaixeSecoVinhetaR10 COMMAND catarina_encaixe_r10_tests)

# R11 - duracao herdada da Central, prioridade de marcadores e encaixe de vinhetas.
add_executable(catarina_marcadores_r11_tests tests/marcadores_heranca_r11_tests.cpp)
target_link_libraries(catarina_marcadores_r11_tests PRIVATE catarina_core)
add_test(NAME MarcadoresHerancaR11 COMMAND catarina_marcadores_r11_tests)

# R12 - sem atenuacao de musica/vinheta/locucao nos encaixes; sem normalizacao oculta.
add_executable(catarina_volume_integral_r12_tests tests/volume_integral_r12_tests.cpp)
target_link_libraries(catarina_volume_integral_r12_tests PRIVATE catarina_core)
add_test(NAME VolumeIntegralSemFadeR12 COMMAND catarina_volume_integral_r12_tests)

# R12 - configurações antigas nao podem reativar fading sem opcao explicita.
if(CATARINA_BUILD_GUI)
    add_executable(catarina_mixstore_r12_tests tests/mixstore_schema_r12_qt_tests.cpp src/ui/mixstore.cpp)
    target_include_directories(catarina_mixstore_r12_tests PRIVATE src/ui)
    target_link_libraries(catarina_mixstore_r12_tests PRIVATE Qt6::Core catarina_core)
    add_test(NAME SemFadeLegadoSchemaR12 COMMAND catarina_mixstore_r12_tests)
endif()

# R15: proximo livre e sobreposicoes comerciais por marcadores do MAPA.
add_executable(catarina_fila_mapa_r15_tests tests/fila_edicao_mapa_r15_tests.cpp)
target_link_libraries(catarina_fila_mapa_r15_tests PRIVATE catarina_core)
add_test(NAME FilaLivreMapaMixagemR15 COMMAND catarina_fila_mapa_r15_tests)

# R18 - TXT operacional: barreira de deck, continuidade manual e GRADE/MAPA
add_executable(catarina_leitura_r18_tests tests/leitura_r18_tests.cpp)
target_link_libraries(catarina_leitura_r18_tests PRIVATE catarina_core)
add_test(NAME LeituraTxtR18 COMMAND catarina_leitura_r18_tests)

# R19: selecao sem repeticao para sorteio pontual da biblioteca (independente do Maker).
add_executable(catarina_library_r19_tests tests/library_draw_r19_tests.cpp)
target_link_libraries(catarina_library_r19_tests PRIVATE catarina_core)
add_test(NAME BibliotecaSorteioR19 COMMAND catarina_library_r19_tests)

# R21C: passagens do MIXER saem pelo audio atual, sem fades/ducking.
add_executable(catarina_mixer_saida_r21c_tests tests/mixer_saida_r21c_tests.cpp)
target_link_libraries(catarina_mixer_saida_r21c_tests PRIVATE catarina_core)
add_test(NAME MixerSaidaR21C COMMAND catarina_mixer_saida_r21c_tests)

# R21D: PAUSA arrastavel em qualquer posicao, inclusive dentro do MAPA/comerciais.
add_executable(catarina_pausa_mapa_r21d_tests tests/pausa_mapa_r21d_tests.cpp)
target_link_libraries(catarina_pausa_mapa_r21d_tests PRIVATE catarina_core)
add_test(NAME PausaDentroDoMapaR21D COMMAND catarina_pausa_mapa_r21d_tests)

# R21D: janela curta, TRILHA em loop interrompe pre-carga e respeita marcadores.
add_executable(catarina_trilha_loop_r21d_tests tests/trilha_loop_r21d_tests.cpp)
target_link_libraries(catarina_trilha_loop_r21d_tests PRIVATE catarina_core)
add_test(NAME TrilhaLoopSemAvancoR21D COMMAND catarina_trilha_loop_r21d_tests)

# R21G: valida a transicao manual sem alterar os encaixes automaticos.
add_executable(catarina_manual_transition_r21g_tests tests/manual_transition_r21g_tests.cpp)
target_link_libraries(catarina_manual_transition_r21g_tests PRIVATE catarina_core)
add_test(NAME ProximoManualSuaveR21G COMMAND catarina_manual_transition_r21g_tests)

# R21L: cartões dentro da lista, seis anteriores, próxima faixa editável.
add_executable(catarina_playlist_cards_r21l_tests tests/playlist_cards_r21l_tests.cpp)
target_link_libraries(catarina_playlist_cards_r21l_tests PRIVATE catarina_core)
add_test(NAME CartoesNaListaEProximoLivreR21L COMMAND catarina_playlist_cards_r21l_tests)

# R21P preparacao: a leitura de duracao usada no ETA nao altera o estado da timeline;
# PAUSA e barreira de horario: o proximo bloco nao pode receber contagem inventada.
add_executable(catarina_contadores_pausa_r21p_tests tests/contadores_pausa_r21p_tests.cpp)
target_link_libraries(catarina_contadores_pausa_r21p_tests PRIVATE catarina_core)
add_test(NAME ContadoresDePausaEBlocoR21P COMMAND catarina_contadores_pausa_r21p_tests)

# R21Q - roteiro de acionamentos da botoneira, sem tocar na timeline AR.
add_executable(catarina_botoneira_r21q_tests tests/botoneira_r21q_navigation_tests.cpp)
target_link_libraries(catarina_botoneira_r21q_tests PRIVATE catarina_core)
add_test(NAME BotoneiraR21QSequencias COMMAND catarina_botoneira_r21q_tests)

# R21V: previsao dinamica somente visual, com bloqueios por PAUSA/TRILHA/TXT.
add_executable(catarina_playlist_forecast_r21v_tests tests/playlist_forecast_r21v_tests.cpp)
target_link_libraries(catarina_playlist_forecast_r21v_tests PRIVATE catarina_core)
add_test(NAME PlaylistForecastR21V COMMAND catarina_playlist_forecast_r21v_tests)

# R21W: PAUSA e TRILHA como paradas operacionais; horario da trilha antes do loop.
add_executable(catarina_trilha_parada_r21w_tests tests/trilha_parada_r21w_tests.cpp)
target_link_libraries(catarina_trilha_parada_r21w_tests PRIVATE catarina_core)
add_test(NAME TrilhaParadaR21W COMMAND catarina_trilha_parada_r21w_tests)

# GRADE/dd-mm-aaaa.txt: nome, codigo individual, sorteio de pasta e HORA CERTA.
add_executable(catarina_daily_editable_r21y_tests tests/daily_grade_editable_r21y_tests.cpp)
target_link_libraries(catarina_daily_editable_r21y_tests PRIVATE catarina_core)
add_test(NAME GradeDiariaEditavelR21Y COMMAND catarina_daily_editable_r21y_tests)

add_executable(catarina_hora_certa_r21z_tests tests/hora_certa_r21z_tests.cpp)
target_link_libraries(catarina_hora_certa_r21z_tests PRIVATE catarina_core)
add_test(NAME HoraCertaSemFraseR21Z COMMAND catarina_hora_certa_r21z_tests)

# R21Z: RDS somente musica real no AR, fallback em intervalos
add_executable(catarina_rds_r21z_tests tests/rds_r21z_tests.cpp)
target_link_libraries(catarina_rds_r21z_tests PRIVATE catarina_core)
add_test(NAME RdsMusaOuIntervaloR21Z COMMAND catarina_rds_r21z_tests)

# R21Z4: comandos operacionais na GRADE e no MAPA comercial,
# sem trocar o tipo do bloco nem enfileirar alem de uma leitura.
add_executable(catarina_mapa_txt_hora_certa_r21z4_tests tests/mapa_txt_hora_certa_r21z4_tests.cpp)
target_link_libraries(catarina_mapa_txt_hora_certa_r21z4_tests PRIVATE catarina_core)
add_test(NAME MapaLeituraHoraCertaR21Z4 COMMAND catarina_mapa_txt_hora_certa_r21z4_tests)

# R21Z5: grade diaria legivel em uma linha por horario, audios por nome,
# sequencia CSV com virgulas e compatibilidade retroativa.
add_executable(catarina_grade_nomes_r21z5_tests tests/grade_nomes_virgulas_r21z5_tests.cpp)
target_link_libraries(catarina_grade_nomes_r21z5_tests PRIVATE catarina_core)
add_test(NAME GradeNomesVirgulasR21Z5 COMMAND catarina_grade_nomes_r21z5_tests)

# R21Z7: duas edicoes concorrentes no mesmo bloco futuro devem coexistir.
add_executable(catarina_sync_conflito_r21z7_tests tests/sync_conflito_operador_txt_r21z7_tests.cpp)
target_link_libraries(catarina_sync_conflito_r21z7_tests PRIVATE catarina_core)
add_test(NAME SyncOperadorTxtR21Z7 COMMAND catarina_sync_conflito_r21z7_tests)

add_executable(catarina_sync_bloco_no_ar_r21z8_tests tests/sync_bloco_no_ar_r21z8_tests.cpp)
target_link_libraries(catarina_sync_bloco_no_ar_r21z8_tests PRIVATE catarina_core)
add_test(NAME SyncProximoNoMesmoBlocoR21Z8 COMMAND catarina_sync_bloco_no_ar_r21z8_tests)

# R21Z9: HORA CERTA e comando de duracao previsional; contadores prosseguem
# com ETA aproximado, enquanto PAUSA/TRILHA seguem como barreiras reais.
add_executable(catarina_hora_certa_eta_r21z9_tests tests/forecast_hora_certa_r21z9_tests.cpp)
target_link_libraries(catarina_hora_certa_eta_r21z9_tests PRIVATE catarina_core)
add_test(NAME HoraCertaContadoresR21Z9 COMMAND catarina_hora_certa_eta_r21z9_tests)

# R21Z10: origem TXT versus edicao real da Playlist, inclusive migracao legado.
add_executable(catarina_sync_origem_txt_r21z10_tests tests/sync_origem_txt_r21z10_tests.cpp)
target_link_libraries(catarina_sync_origem_txt_r21z10_tests PRIVATE catarina_core)
add_test(NAME SyncOrigemTXTvsOperadorR21Z10 COMMAND catarina_sync_origem_txt_r21z10_tests)

# R21Z11: regressao com checagens ativas inclusive em Release (-DNDEBUG).
add_executable(catarina_sync_real_r21z11_tests tests/sync_real_v2026_r21z11_tests.cpp)
target_link_libraries(catarina_sync_real_r21z11_tests PRIVATE catarina_core)
add_test(NAME SyncTXTSubstituicaoRealR21Z11 COMMAND catarina_sync_real_r21z11_tests)
add_executable(catarina_sync_end_to_end_r21z11_tests tests/sync_end_to_end_r21z11_tests.cpp)
target_link_libraries(catarina_sync_end_to_end_r21z11_tests PRIVATE catarina_core)
add_test(NAME SyncTXTRealAcervoPendenteR21Z11 COMMAND catarina_sync_end_to_end_r21z11_tests)

# CTEST precisa executar ASSERT mesmo quando o Windows compila em Release.
# Evita resultados "aprovados" de testes que foram otimizados para fora.
get_property(_catarina_targets DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" PROPERTY BUILDSYSTEM_TARGETS)
foreach(_target IN LISTS _catarina_targets)
    if(_target MATCHES "_tests$")
        if(MSVC)
            target_compile_options(${_target} PRIVATE /UNDEBUG)
        else()
            target_compile_options(${_target} PRIVATE -UNDEBUG)
        endif()
    endif()
endforeach()

# R21Z12 - regressao real: TXT substitui musica, exclui vinheta e deixa
# intocados TODOS os outros audios, mesmo com operacao local ou pendencia.
add_executable(catarina_sync_delete_vinheta_r21z12_tests tests/sync_delete_vinheta_r21z12_tests.cpp)
target_link_libraries(catarina_sync_delete_vinheta_r21z12_tests PRIVATE catarina_core)
add_test(NAME SyncTxtTrocaEExclusaoSemDuplicarR21Z12 COMMAND catarina_sync_delete_vinheta_r21z12_tests)
if(MSVC)
    target_compile_options(catarina_sync_delete_vinheta_r21z12_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(catarina_sync_delete_vinheta_r21z12_tests PRIVATE -UNDEBUG)
endif()

# R21Z13: restauracao de bloco futuro e previsao com PENDENTE=0s.
add_executable(catarina_restore_pending_r21z13_tests tests/restore_pending_r21z13_tests.cpp)
target_link_libraries(catarina_restore_pending_r21z13_tests PRIVATE catarina_core)
add_test(NAME RestorePendingZeroR21Z13 COMMAND catarina_restore_pending_r21z13_tests)

# R21Z14: o bloco esvaziado pode voltar exatamente ao snapshot inicial.
# A janela de 5 minutos e o menu sao controlados na interface Qt6.
add_executable(catarina_undo_bloco_r21z14_tests tests/desfazer_bloco_r21z14_tests.cpp)
target_link_libraries(catarina_undo_bloco_r21z14_tests PRIVATE catarina_core)
add_test(NAME DesfazerEsvaziamentoR21Z14 COMMAND catarina_undo_bloco_r21z14_tests)

# R21Z15: caso real 12h25 do TXT recebido em 22/11, sem depender de acervo externo
add_executable(catarina_sync_1225_r21z15_tests tests/sync_1225_repeticoes_r21z15_tests.cpp)
target_link_libraries(catarina_sync_1225_r21z15_tests PRIVATE catarina_core)
add_test(NAME SyncRepeticoes1225R21Z15 COMMAND catarina_sync_1225_r21z15_tests)

# R21Z16: programacao semanal e locucoes A/B, sem Qt.
add_executable(catarina_programacao_r21z16_tests tests/radio_programs_r21z16_tests.cpp)
target_link_libraries(catarina_programacao_r21z16_tests PRIVATE catarina_core)
add_test(NAME ProgramacaoR21Z16 COMMAND catarina_programacao_r21z16_tests)

# R21Z16: Hora Certa com FR/HORA/MIN pre-carregados e MIX no sinal da vinheta.
add_executable(catarina_hora_certa_marcadores_r21z16_tests tests/hora_certa_marcadores_r21z16_tests.cpp)
target_link_libraries(catarina_hora_certa_marcadores_r21z16_tests PRIVATE catarina_core)
add_test(NAME HoraCertaMarcadoresR21Z16 COMMAND catarina_hora_certa_marcadores_r21z16_tests)

# R21Z18: monitor e restaurador externos, independentes do player AR.
# Nao executam nem sincronizam audio: so supervisao e dados sem MP3/WAV.
if(CATARINA_BUILD_GUI)
    qt_add_executable(CatarinaSupervisor src/ui/watchdog_main.cpp)
    target_link_libraries(CatarinaSupervisor PRIVATE Qt6::Core catarina_core)
    set_target_properties(CatarinaSupervisor PROPERTIES WIN32_EXECUTABLE ON)

    qt_add_executable(CatarinaRestaurador
        src/ui/backuprestore_main.cpp
        src/ui/backupmanager.cpp src/ui/backupmanager.hpp)
    target_link_libraries(CatarinaRestaurador PRIVATE Qt6::Widgets)
    set_target_properties(CatarinaRestaurador PROPERTIES WIN32_EXECUTABLE ON)

    qt_add_executable(catarina_backup_r21z18_tests
        tests/backup_r21z18_tests.cpp
        src/ui/backupmanager.cpp src/ui/backupmanager.hpp)
    target_link_libraries(catarina_backup_r21z18_tests PRIVATE Qt6::Core)
    add_test(NAME BackupDadosSemAudioR21Z18 COMMAND catarina_backup_r21z18_tests)
endif()

add_executable(catarina_probe_duration_tests tests/probe_duration_tests.cpp)
target_include_directories(catarina_probe_duration_tests PRIVATE src/core)
add_test(NAME ProbeDuracaoIsolada117 COMMAND catarina_probe_duration_tests)

# R21Z18: politicas de retomada e circuito de reinicio testados sem Qt/GUI.
add_executable(catarina_recovery_r21z18_tests tests/recovery_r21z18_tests.cpp)
target_link_libraries(catarina_recovery_r21z18_tests PRIVATE catarina_core)
add_test(NAME RecuperacaoSemReplayR21Z18 COMMAND catarina_recovery_r21z18_tests)

# R21Z18B: o ultimo MIN_YY pode antecipar musica/vinheta com perfil global;
# locucoes A/B e gravadas recebem perfil proprio, sem afetar MAPA/TXT/FIXO.
add_executable(catarina_voice_hour_r21z18b_tests tests/voice_hour_global_mix_r21z18b_tests.cpp)
target_link_libraries(catarina_voice_hour_r21z18b_tests PRIVATE catarina_core)
add_test(NAME MixGlobalLocucoesHoraCertaR21Z18B COMMAND catarina_voice_hour_r21z18b_tests)

# R21Z18D — testes reais com Timeline e calculo de horizonte entre dias
add_executable(catarina_long_horizon_r21z18d_tests tests/long_horizon_r21z18d_tests.cpp)
target_link_libraries(catarina_long_horizon_r21z18d_tests PRIVATE catarina_core)
add_test(NAME PrevisaoEstendidaR21Z18D COMMAND catarina_long_horizon_r21z18d_tests)
add_executable(catarina_punctuality_r21z18d_tests tests/punctuality_r21z18d_tests.cpp)
target_link_libraries(catarina_punctuality_r21z18d_tests PRIVATE catarina_core)
add_test(NAME PontualidadeProgramasR21Z18D COMMAND catarina_punctuality_r21z18d_tests)

# R21Z18D: vinheta de abertura como marco reutilizavel por PROGRAMA
add_executable(catarina_opening_audio_r21z18d_tests tests/opening_audio_r21z18d_tests.cpp)
target_link_libraries(catarina_opening_audio_r21z18d_tests PRIVATE catarina_core)
add_test(NAME AberturaProgramasR21Z18D COMMAND catarina_opening_audio_r21z18d_tests)

add_executable(catarina_tts_staging_tests tests/tts_staging_test.cpp)
target_link_libraries(catarina_tts_staging_tests PRIVATE catarina_core)
add_test(NAME TxtCodigosTtsR21Z18F COMMAND catarina_tts_staging_tests)

# REV6.9.1: categoria GERAL e seu contrato de cadastro/grade.
add_executable(catarina_geral_rev691_tests tests/geral_rev691_test.cpp)
target_link_libraries(catarina_geral_rev691_tests PRIVATE catarina_core)
add_test(NAME CategoriaGeralRev691 COMMAND catarina_geral_rev691_tests)

# REV6.12.2 - recuperacao explicita de vinculos e preservacao de identidade.
add_executable(catarina_acervo_rev6122_tests tests/acervo_rev6122_tests.cpp)
target_link_libraries(catarina_acervo_rev6122_tests PRIVATE catarina_core)
add_test(NAME AcervoLivreRev6122 COMMAND catarina_acervo_rev6122_tests)

# REV6.12.3 - staged scan without live writes and stale snapshot protection.
add_executable(catarina_snapshot_rev6123_tests tests/catalog_snapshot_rev6123_tests.cpp)
target_link_libraries(catarina_snapshot_rev6123_tests PRIVATE catarina_core)
add_test(NAME CatalogSnapshotRev6123 COMMAND catarina_snapshot_rev6123_tests)

# REV6.12.4 - carga atomica em lote, equivalencia e protecoes de edicao.
add_executable(catarina_playlist_performance_rev6124_tests tests/playlist_performance_rev6124_tests.cpp)
target_link_libraries(catarina_playlist_performance_rev6124_tests PRIVATE catarina_core)
add_test(NAME PlaylistPerformanceRev6124 COMMAND catarina_playlist_performance_rev6124_tests)

# REV6.12.5 - vinculos antigos de vinhetas e resolucao da GRADE.
add_executable(catarina_vinhetas_rev6125_tests tests/vinhetas_rev6125_tests.cpp)
target_link_libraries(catarina_vinhetas_rev6125_tests PRIVATE catarina_core)
add_test(NAME VinhetasVinculosRev6125 COMMAND catarina_vinhetas_rev6125_tests)

# REV6.12.6 - vinhetas recadastradas com novo ID e caminhos persistidos.
add_executable(catarina_vinhetas_rev6126_tests tests/vinhetas_rev6126_tests.cpp)
target_link_libraries(catarina_vinhetas_rev6126_tests PRIVATE catarina_core)
add_test(NAME VinhetasRecadastradasRev6126 COMMAND catarina_vinhetas_rev6126_tests)

# REV6.12.7 - recuperacao segura de vinhetas tambem no MAPA.
add_executable(catarina_vinhetas_mapa_rev6127_tests tests/vinhetas_mapa_rev6127_tests.cpp)
target_link_libraries(catarina_vinhetas_mapa_rev6127_tests PRIVATE catarina_core)
add_test(NAME VinhetasMapaRev6127 COMMAND catarina_vinhetas_mapa_rev6127_tests)

# REV6.13.0 — cache de posicao e identidade do conteudo da grade.
add_executable(catarina_timeline_cache_rev6130_tests tests/timeline_cache_rev6130_tests.cpp)
target_link_libraries(catarina_timeline_cache_rev6130_tests PRIVATE catarina_core)
add_test(NAME TimelineCacheRev6130 COMMAND catarina_timeline_cache_rev6130_tests)

# REV6.13.1 - protecao da selecao da saida oficial.
add_executable(catarina_air_route_rev6131_tests tests/air_route_rev6131_tests.cpp)
target_link_libraries(catarina_air_route_rev6131_tests PRIVATE catarina_core)
add_test(NAME AirRouteRev6131 COMMAND catarina_air_route_rev6131_tests)

# REV6.13.2 - monitor de desempenho com memoria limitada.
add_executable(catarina_performance_rev6132_tests tests/performance_rev6132_tests.cpp)
target_link_libraries(catarina_performance_rev6132_tests PRIVATE catarina_core)
add_test(NAME PerformanceMonitorRev6132 COMMAND catarina_performance_rev6132_tests)

# REV6.13.3 - round-trip Qt do repositorio oficial.
if(CATARINA_BUILD_GUI)
    qt_add_executable(catarina_daily_repository_rev6133_tests tests/daily_repository_rev6133_tests.cpp src/ui/dailyrepository.cpp)
    target_include_directories(catarina_daily_repository_rev6133_tests PRIVATE src/ui)
    target_link_libraries(catarina_daily_repository_rev6133_tests PRIVATE Qt6::Core catarina_core)
    add_test(NAME DailyRepositoryRev6133 COMMAND catarina_daily_repository_rev6133_tests)
endif()

add_executable(catarina_rev6134_blocks_tests tests/rev6134_blocks_tests.cpp)
target_link_libraries(catarina_rev6134_blocks_tests PRIVATE catarina_core)
add_test(NAME BlocksAndPreparedFutureRev6134 COMMAND catarina_rev6134_blocks_tests)

add_executable(catarina_music_rules_rev6136_tests tests/music_rules_rev6136_tests.cpp)
target_link_libraries(catarina_music_rules_rev6136_tests PRIVATE catarina_core)
add_test(NAME MusicRulesRev6136 COMMAND catarina_music_rules_rev6136_tests)
if(CATARINA_BUILD_GUI)
    add_executable(catarina_music_rules_qt_rev6136_tests tests/music_rules_qt_rev6136_tests.cpp)
    target_include_directories(catarina_music_rules_qt_rev6136_tests PRIVATE src/ui)
    target_link_libraries(catarina_music_rules_qt_rev6136_tests PRIVATE catarina_core Qt6::Core)
    add_test(NAME MusicRulesIdentityQtRev6136 COMMAND catarina_music_rules_qt_rev6136_tests)
endif()

add_executable(catarina_vinhetas_nomes_rev6136a_tests tests/vinhetas_nomes_rev6136a_tests.cpp)
target_link_libraries(catarina_vinhetas_nomes_rev6136a_tests PRIVATE catarina_core)
add_test(NAME VinhetasNomesRev6136A COMMAND catarina_vinhetas_nomes_rev6136a_tests)

add_executable(catarina_smart_music_rev6138_tests tests/smart_music_rev6138_tests.cpp)
target_link_libraries(catarina_smart_music_rev6138_tests PRIVATE catarina_core)
add_test(NAME SmartMusicAndBlockCacheRev6138 COMMAND catarina_smart_music_rev6138_tests)

find_package(Threads REQUIRED)
add_executable(catarina_latest_write_rev6139_tests tests/latest_write_rev6139_tests.cpp)
target_link_libraries(catarina_latest_write_rev6139_tests PRIVATE catarina_core Threads::Threads)
add_test(NAME LatestWriteQueueRev6139 COMMAND catarina_latest_write_rev6139_tests)
if(CATARINA_BUILD_GUI)
    target_link_libraries(CatarinaAutomacaoFM PRIVATE Threads::Threads)
    target_link_libraries(catarina_daily_repository_rev6133_tests PRIVATE Threads::Threads)
    qt_add_executable(catarina_legacy_mirror_rev6139_tests tests/legacy_mirror_rev6139_tests.cpp src/ui/legacy_mirror_writer.cpp src/ui/dailyrepository.cpp)
    target_include_directories(catarina_legacy_mirror_rev6139_tests PRIVATE src/ui)
    target_link_libraries(catarina_legacy_mirror_rev6139_tests PRIVATE Qt6::Core catarina_core Threads::Threads)
    add_test(NAME LegacyMirrorRev6139 COMMAND catarina_legacy_mirror_rev6139_tests)
endif()

add_executable(catarina_air_seek_rev61313_tests tests/air_seek_rev61313_tests.cpp)
target_include_directories(catarina_air_seek_rev61313_tests PRIVATE src/core)
add_test(NAME AirSeekRev61313 COMMAND catarina_air_seek_rev61313_tests)

add_executable(catarina_refrain_range_rev61314_tests tests/refrain_range_rev61314_tests.cpp)
target_include_directories(catarina_refrain_range_rev61314_tests PRIVATE src/core)
add_test(NAME RefrainRangeRev61314 COMMAND catarina_refrain_range_rev61314_tests)
add_executable(catarina_marker_wave_rev61314a_tests tests/marker_wave_rev61314a_tests.cpp)
target_include_directories(catarina_marker_wave_rev61314a_tests PRIVATE src/core)
add_test(NAME MarkerWaveRev61314A COMMAND catarina_marker_wave_rev61314a_tests)

add_executable(catarina_refrain_suggestion_tests tests/refrain_suggestion_test.cpp)
target_include_directories(catarina_refrain_suggestion_tests PRIVATE src/core)
add_test(NAME SugestaoRefraoRev615 COMMAND catarina_refrain_suggestion_tests)

add_executable(catarina_refrain_fade_rev616_tests tests/refrain_fade_rev616_test.cpp)
target_include_directories(catarina_refrain_fade_rev616_tests PRIVATE src/core)
add_test(NAME FadeRefraoRev616 COMMAND catarina_refrain_fade_rev616_tests)

add_executable(catarina_stamp_mix_rev617_tests tests/stamp_mix_rev617_tests.cpp)
target_include_directories(catarina_stamp_mix_rev617_tests PRIVATE src/core)
add_test(NAME CarimboMixRev617 COMMAND catarina_stamp_mix_rev617_tests)

if(CATARINA_BUILD_GUI)
    add_executable(catarina_stamp_cache_rev617a_tests tests/stamp_cache_rev617a_tests.cpp)
    target_include_directories(catarina_stamp_cache_rev617a_tests PRIVATE src/core src/ui)
    target_link_libraries(catarina_stamp_cache_rev617a_tests PRIVATE Qt6::Core Qt6::Multimedia)
    add_test(NAME CarimboCacheRev617A COMMAND catarina_stamp_cache_rev617a_tests)
endif()

add_executable(catarina_rolling_equivalence_rev6140_tests tests/rolling_view_equivalence_rev6140.cpp)
target_link_libraries(catarina_rolling_equivalence_rev6140_tests PRIVATE catarina_core)
add_test(NAME RollingViewEquivalenceRev6140 COMMAND catarina_rolling_equivalence_rev6140_tests)

add_executable(catarina_tts_refrain_rev6141_tests tests/tts_refrain_rev6141_tests.cpp)
target_link_libraries(catarina_tts_refrain_rev6141_tests PRIVATE catarina_core)
add_test(NAME TtsRefrainRev6141 COMMAND catarina_tts_refrain_rev6141_tests)
add_executable(catarina_local_delete_rev6141_tests tests/local_delete_rev6141_tests.cpp)
target_link_libraries(catarina_local_delete_rev6141_tests PRIVATE catarina_core)
add_test(NAME LocalDeleteRev6141 COMMAND catarina_local_delete_rev6141_tests)

add_executable(catarina_day_preparation_rev6144_tests tests/day_preparation_rev6144_tests.cpp)
target_link_libraries(catarina_day_preparation_rev6144_tests PRIVATE catarina_core)
add_test(NAME DayPreparationRev6144 COMMAND catarina_day_preparation_rev6144_tests)

add_executable(catarina_parallel_day_rev6145_tests tests/parallel_day_rev6145_tests.cpp)
target_link_libraries(catarina_parallel_day_rev6145_tests PRIVATE catarina_core Threads::Threads)
add_test(NAME ParallelDayRev6145 COMMAND catarina_parallel_day_rev6145_tests)

add_executable(catarina_file_volume_rev6146b_tests tests/file_volume_rev6146b_tests.cpp)
target_include_directories(catarina_file_volume_rev6146b_tests PRIVATE src/core)
add_test(NAME FileVolumeRev6146B COMMAND catarina_file_volume_rev6146b_tests)

if(CATARINA_BUILD_GUI)
    add_executable(catarina_audio_properties_rev149b_tests tests/audio_properties_rev149b_tests.cpp)
    target_include_directories(catarina_audio_properties_rev149b_tests PRIVATE src/core src/ui)
    target_link_libraries(catarina_audio_properties_rev149b_tests PRIVATE Qt6::Core Qt6::Multimedia Threads::Threads)
    add_test(NAME AudioPropertiesRev149B COMMAND catarina_audio_properties_rev149b_tests)
endif()

add_executable(catarina_fixo_flex_rev6149d_tests tests/fixo_flex_rev6149d_tests.cpp)
target_link_libraries(catarina_fixo_flex_rev6149d_tests PRIVATE catarina_core)
add_test(NAME FixoFlexRev6149D COMMAND catarina_fixo_flex_rev6149d_tests)

# REV6.14.9E: janela de aviso exclusivamente visual.
add_executable(catarina_aviso_fixo_rev6149e_tests tests/aviso_fixo_rev6149e_tests.cpp)
target_link_libraries(catarina_aviso_fixo_rev6149e_tests PRIVATE catarina_core)
add_test(NAME AvisoFixoRev6149E COMMAND catarina_aviso_fixo_rev6149e_tests)

# REV6.14.9F: fade de saida do FIXO, sem modificar as regras de disparo.
add_executable(catarina_fixo_fade_rev6149f_tests tests/fixo_fade_rev6149f_tests.cpp)
target_link_libraries(catarina_fixo_fade_rev6149f_tests PRIVATE catarina_core)
add_test(NAME FixoFadeRev6149F COMMAND catarina_fixo_fade_rev6149f_tests)

add_executable(catarina_release101_tests tests/release101_tests.cpp)
target_link_libraries(catarina_release101_tests PRIVATE catarina_core)
add_test(NAME Release101DefaultsMissingLegacy COMMAND catarina_release101_tests)

# Hotfix 1.0.5: ausencias do TXT nao consomem duracao estimada.
add_executable(catarina_ausentes_tempo_101_tests tests/ausentes_tempo_101_tests.cpp)
target_link_libraries(catarina_ausentes_tempo_101_tests PRIVATE catarina_core)
add_test(NAME AusentesTempo101 COMMAND catarina_ausentes_tempo_101_tests)

add_executable(catarina_release102_tests tests/release102_tests.cpp)
target_link_libraries(catarina_release102_tests PRIVATE catarina_core)
add_test(NAME Release102GroupsNativeClock COMMAND catarina_release102_tests)

add_executable(catarina_release103_code_edit_tests tests/release103_code_edit_tests.cpp)
target_include_directories(catarina_release103_code_edit_tests PRIVATE src/ui)
target_link_libraries(catarina_release103_code_edit_tests PRIVATE catarina_core)
add_test(NAME Release103CodeEditStaged COMMAND catarina_release103_code_edit_tests)

add_executable(catarina_fixed_projection_105_tests tests/fixed_projection_105_tests.cpp)
target_link_libraries(catarina_fixed_projection_105_tests PRIVATE catarina_core)
add_test(NAME PrevisaoFixo105 COMMAND catarina_fixed_projection_105_tests)

add_executable(catarina_validity_108_tests tests/validity_108_tests.cpp)
target_link_libraries(catarina_validity_108_tests PRIVATE catarina_core)
add_test(NAME Validity108 COMMAND catarina_validity_108_tests)

add_executable(catarina_validity_109_hours_tests tests/validity_109_hours_tests.cpp)
target_link_libraries(catarina_validity_109_hours_tests PRIVATE catarina_core)
add_test(NAME Validity109Hours COMMAND catarina_validity_109_hours_tests)

add_executable(catarina_acervo_110_tests tests/acervo_110_tests.cpp)
target_link_libraries(catarina_acervo_110_tests PRIVATE catarina_core)
add_test(NAME Acervo110 COMMAND catarina_acervo_110_tests)

add_executable(catarina_mapa_112_tests tests/mapa_112_tests.cpp)
target_link_libraries(catarina_mapa_112_tests PRIVATE catarina_core)
add_test(NAME Mapa112 COMMAND catarina_mapa_112_tests)
