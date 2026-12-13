cmake_minimum_required(VERSION 3.20)
project(CeimGS LANGUAGES C)

# The operator build must run without the Visual Studio debug CRT installed.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# The actual production application has its OWN build graph.
# Deliberately do not import MP29/MP30 headless-runner target source lists.
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(ceimgs_game STATIC
    ceimgs/outro.c
    apple_iigs/src/ending/rastan_end_panorama_sources.c
    apple_iigs/src/ending/rastan_end_panorama.c
    apple_iigs/src/ending/rastan_end_initial_screen.c
    apple_iigs/src/ending/rastan_end_shape_register.c
    apple_iigs/src/ending/rastan_end_shapes.c
    apple_iigs/src/ending/rastan_end_credits.c
    apple_iigs/src/ending/rastan_end_credit_pixels.c
    apple_iigs/src/ending/rastan_end_palette.c
    apple_iigs/src/ending/rastan_end_shadow.c
    apple_iigs/src/ending/rastan_end_supervisor.c
    apple_iigs/src/enemies/rastan_fish_scheduler.c
    apple_iigs/src/enemies/rastan_resident_fish.c
    apple_iigs/src/enemies/rastan_resident_fish_runtime.c
    apple_iigs/src/frontend/rastan_attract_control.c
    apple_iigs/src/session/rastan_session_transition_request.c
    apple_iigs/src/mechanics/rastan_stage_motion_runtime.c
    apple_iigs/src/player/rastan_player_contact_mailbox.c
    apple_iigs/src/enemies/rastan_snake_runtime.c
    apple_iigs/src/enemies/rastan_snake_terrain_runtime.c
    apple_iigs/src/enemies/rastan_snake_collision.c
    apple_iigs/src/enemies/rastan_snake_scheduler.c
    apple_iigs/src/enemies/rastan_dcbskel_shared.c
    apple_iigs/src/enemies/rastan_dcbskel_enemies.c
    apple_iigs/src/enemies/rastan_dcbskel_runtime.c
    apple_iigs/src/enemies/rastan_dcbskel_terrain.c
    apple_iigs/src/enemies/rastan_dcbskel_collision.c
    apple_iigs/src/enemies/rastan_dcbskel_skeleton_combat.c
    apple_iigs/src/enemies/rastan_dcbskel_scheduler.c
    apple_iigs/src/effects/rastan_cloud_scheduler.c
    apple_iigs/src/effects/rastan_cloud_runtime.c
    apple_iigs/src/mechanics/rastan_segmented_spear_runtime.c
    apple_iigs/src/enemies/rastan_ground_warrior_scheduler.c
    apple_iigs/src/enemies/rastan_ground_warrior_collision.c
    apple_iigs/src/enemies/rastan_resident_ground_warriors.c
    apple_iigs/src/enemies/rastan_resident_ground_warriors_runtime.c
    apple_iigs/src/mechanics/rastan_resident_ground_terrain.c
    apple_iigs/src/enemies/rastan_many_armed_bug.c
    apple_iigs/src/enemies/rastan_many_armed_bug_runtime.c
    apple_iigs/src/enemies/rastan_many_armed_bug_collision.c
    apple_iigs/src/enemies/rastan_many_armed_bug_scheduler.c
    apple_iigs/src/enemies/rastan_chimera_kemmler.c
    apple_iigs/src/enemies/rastan_chimera_runtime.c
    apple_iigs/src/enemies/rastan_chimera_terrain_runtime.c
    apple_iigs/src/enemies/rastan_chimera_collision.c
    apple_iigs/src/enemies/rastan_chimera_scheduler.c

    apple_iigs/src/bosses/rastan_graton_scheduler.c
    apple_iigs/src/bosses/rastan_graton_runtime.c
    apple_iigs/src/bosses/rastan_graton.c
    apple_iigs/src/progression/rastan_post_boss_runtime.c
    apple_iigs/src/hazards/rastan_stage_orchestration.c
    apple_iigs/src/bosses/rastan_slay_scheduler.c
    apple_iigs/src/bosses/rastan_slay_runtime.c
    apple_iigs/src/bosses/rastan_symplegades_scheduler.c
    apple_iigs/src/hazards/rastan_lightning.c
    apple_iigs/src/hazards/rastan_lightning_runtime.c
    apple_iigs/src/hazards/rastan_lightning_scheduler.c
    apple_iigs/src/bosses/rastan_symplegades_runtime.c
    apple_iigs/src/bosses/rastan_dragon_runtime.c
    apple_iigs/src/bosses/rastan_dragon_scheduler.c
    apple_iigs/src/bosses/rastan_dragon_subordinates.c
    apple_iigs/src/bosses/rastan_dragon_fire_scheduler.c
    apple_iigs/src/bosses/rastan_dragon_death_scheduler.c
    apple_iigs/src/bosses/rastan_slay.c
    apple_iigs/src/bosses/rastan_dragon.c
    apple_iigs/src/bosses/rastan_symplegades.c

    apple_iigs/src/enemies/rastan_dcbb_collision.c
    apple_iigs/src/enemies/rastan_dcbb_movement_runtime.c
    apple_iigs/src/enemies/rastan_dcbb_scheduler.c
    apple_iigs/src/enemies/rastan_dcbb_weapon_compositor.c
    apple_iigs/src/enemies/rastan_dcbb_melee_runtime.c
    apple_iigs/src/enemies/rastan_dcbb_melee_climber.c
    apple_iigs/src/enemies/rastan_dcbb_terrain_runtime.c
    apple_iigs/src/enemies/rastan_medusa_scheduler.c
    apple_iigs/src/enemies/rastan_medusa_runtime.c
    apple_iigs/src/enemies/rastan_medusa_collision.c
    apple_iigs/src/enemies/rastan_enemy_death.c
    apple_iigs/src/items/rastan_item_scheduler.c
    apple_iigs/src/items/rastan_item_effect_runtime.c
    apple_iigs/src/items/rastan_items.c
    apple_iigs/src/frontend/rastan_game_over_presenter.c
    apple_iigs/src/frontend/rastan_highscore_editor.c
    apple_iigs/src/audio/rastan_audio_enable_state.c
    apple_iigs/src/audio/rastan_audio_quiesce.c
    apple_iigs/src/frontend/rastan_frontend_page_clear.c
    apple_iigs/src/frontend/rastan_input_wait.c
    ceimgs/attract.c
    ceimgs/highscore_storage.c
    apple_iigs/src/frontend/rastan_title_attract.c
    apple_iigs/src/frontend/rastan_equipment_roll.c
    apple_iigs/src/frontend/rastan_chronicle_highscore.c
    ceimgs/game.c
    ceimgs/resources.c
    ceimgs/session.c
    apple_iigs/src/session/rastan_session_players.c
    ceimgs/play.c
    ceimgs/enhanced/gameplay.c
    ceimgs/enhanced/winged_man.c
    ceimgs/enhanced/ground_warrior.c
    ceimgs/enhanced/mantis.c
    ceimgs/enhanced/kemmler.c
    ceimgs/music.c
    ceimgs/doc_phase.c
    ceimgs/doc_volume.c
    ceimgs/doc_irq.c
    ceimgs/doc_output.c
    apple_iigs/src/audio/rastan_audio_sequence_init.c
    apple_iigs/src/audio/rastan_audio_command.c
    apple_iigs/src/audio/rastan_scanline_audio.c
    apple_iigs/src/audio/rastan_doc_irq_handlers.c
    apple_iigs/src/frontend/rastan_continue_prompt.c
    apple_iigs/src/rendering/rastan_throne_blit.c
    apple_iigs/src/hazards/rastan_exit_setpieces.c
    apple_iigs/src/session/rastan_respawn_bootstrap.c
    apple_iigs/src/progression/rastan_lives.c
    apple_iigs/src/player/rastan_player_defense.c
    apple_iigs/src/player/rastan_player_hit_pipeline.c
    apple_iigs/src/enemies/rastan_pursuit_flyer_scheduler.c
    apple_iigs/src/enemies/rastan_flying_pest_scheduler.c
    apple_iigs/src/enemies/rastan_resident_flying_runtime.c
    apple_iigs/src/enemies/rastan_resident_flying_enemies.c
    apple_iigs/src/effects/rastan_combat_effects.c
    apple_iigs/src/effects/rastan_impact_runtime.c
    apple_iigs/src/mechanics/rastan_scheduled_collision.c
    apple_iigs/src/mechanics/rastan_dcb_view_event_gate.c
    apple_iigs/src/mechanics/rastan_resident_mechanism_runtime.c
    apple_iigs/src/mechanics/rastan_cyclic_upward_runtime.c
    apple_iigs/src/mechanics/rastan_platform_torch_runtime.c
    apple_iigs/src/hazards/rastan_rock_runtime.c
    apple_iigs/src/hazards/rastan_flame_ice_runtime.c
    apple_iigs/src/projectiles/rastan_fire_sword_projectile_scheduler.c
    apple_iigs/src/projectiles/rastan_projectiles.c
    apple_iigs/src/projectiles/rastan_fire_sword_projectile_runtime.c

    apple_iigs/src/items/rastan_weapon_pickup_scheduler.c
    apple_iigs/src/items/rastan_weapon_pickup_runtime.c
    apple_iigs/src/items/rastan_weapon_pickups.c
    apple_iigs/src/progression/rastan_score.c
    apple_iigs/src/hazards/rastan_swinging_rope_scheduler.c
    apple_iigs/src/hazards/rastan_swinging_rope_runtime.c

    apple_iigs/src/audio/rastan_sfx_service.c
    apple_iigs/src/audio/rastan_wave_sfx_service.c
    apple_iigs/src/session/rastan_phase_rebuild.c
    apple_iigs/src/frontend/rastan_pause.c
    apple_iigs/src/enemies/rastan_pest_wave.c
    apple_iigs/src/encounters/rastan_encounter_scheduler.c
    apple_iigs/src/encounters/rastan_encounters.c
    apple_iigs/src/audio/rastan_audio_services.c
    apple_iigs/src/mechanics/rastan_collision_runtime.c
    apple_iigs/src/hazards/rastan_swinging_rope_renderer.c

    apple_iigs/src/player/rastan_player_pipeline.c
    apple_iigs/src/player/rastan_player_move.c
    apple_iigs/src/player/rastan_player_dispatch.c
    apple_iigs/src/player/rastan_player_ground.c
    apple_iigs/src/player/rastan_player_locomotion.c
    apple_iigs/src/player/rastan_player_action2.c
    apple_iigs/src/player/rastan_player_retail_states.c
    apple_iigs/src/player/rastan_player_state_gates.c
    apple_iigs/src/player/rastan_player_input_scratch.c
    apple_iigs/src/player/rastan_player_aux_terrain.c
    apple_iigs/src/player/rastan_player_camera_tail.c
    apple_iigs/src/camera/rastan_camera_scroll.c
    apple_iigs/src/camera/rastan_camera_blockers.c
    apple_iigs/src/rendering/rastan_updateh_renderer.c
    apple_iigs/src/rendering/rastan_updatev_renderer.c
    apple_iigs/src/rendering/rastan_initial_viewport.c
    apple_iigs/src/protection/rastan_integrity_checker.c
    apple_iigs/src/projectiles/rastan_fire_sword_snapshot.c
    apple_iigs/src/rendering/rastan_draw_queue.c
    apple_iigs/src/rendering/rastan_restore_stack.c
    apple_iigs/src/rendering/rastan_frame_shapes.c
    apple_iigs/src/rendering/rastan_shape_executor.c
    apple_iigs/src/player/rastan_player_slot0.c
    apple_iigs/src/player/rastan_player_attack_geometry.c
    apple_iigs/src/player/rastan_player_retail_render.c
    apple_iigs/src/player/rastan_player_weapons.c
    apple_iigs/src/rendering/rastan_scroll_copy.c
    apple_iigs/src/session/rastan_session_supervisor.c
    apple_iigs/src/hud/rastan_item_hud.c
    apple_iigs/src/protection/rastan_anti_piracy_payload.c
    apple_iigs/src/dcb/rastan_dcb_runtime.c
    apple_iigs/src/mechanics/rastan_terrain_primitives.c
    apple_iigs/src/mechanics/rastan_terrain_classifier.c
    apple_iigs/src/mechanics/rastan_collision_input.c
    apple_iigs/src/mechanics/rastan_breakable_block_scheduler.c
    apple_iigs/src/mechanics/rastan_breakable_stage_state.c
    apple_iigs/src/mechanics/rastan_breakable_block_runtime.c
    apple_iigs/src/hazards/rastan_fixed_activation.c
    apple_iigs/src/hazards/rastan_fixed_activation_records.c
    apple_iigs/src/hazards/rastan_fixed_callback_executor.c
    apple_iigs/src/progression/rastan_checkpoints.c
    platform/rastan_pipeline_presented.c
    platform/rastan_session_presented.c
    platform/rastan_visible_viewport.c
    platform/rastan_win_keyboard_input.c
    apple_iigs/src/session/rastan_new_game_reset.c
    apple_iigs/src/rng/rastan_rng.c
    apple_iigs/src/hud/rastan_gameplay_hud_reset.c
    apple_iigs/src/hud/rastan_health_status.c
    apple_iigs/src/rendering/rastan_numeric_text.c
    apple_iigs/src/hud/rastan_hud_text.c
    apple_iigs/src/rendering/rastan_text_renderer.c
    apple_iigs/src/progression/rastan_scoreboard.c
    apple_iigs/src/progression/rastan_lives_round_hud.c
    apple_iigs/src/progression/rastan_progression.c
    apple_iigs/src/session/rastan_runtime_load_map.c
    apple_iigs/src/session/rastan_stage_runtime.c
    apple_iigs/src/rendering/rastan_shape_compiler.c
    apple_iigs/src/rendering/rastan_shape_build.c
    apple_iigs/src/frontend/rastan_frontend_loop.c
    apple_iigs/src/frontend/rastan_highscore.c
    apple_iigs/src/resources/rastan_lzw.c
    apple_iigs/src/frontend/rastan_title_presenter.c
)
option(CEIMGS_DOC_CANDIDATE "Enable DOC phase-boundary correction" ON)
if(CEIMGS_DOC_CANDIDATE)
    target_compile_definitions(ceimgs_game PRIVATE CEIMGS_DOC_CANDIDATE=1)
endif()
option(CEIMGS_DOC_VOLUME_RESPONSE "Enable hardware-derived DOC volume response" ON)
if(CEIMGS_DOC_VOLUME_RESPONSE)
    target_compile_definitions(ceimgs_game PRIVATE CEIMGS_DOC_VOLUME_RESPONSE=1)
endif()
option(CEIMGS_DOC_IRQ_CANDIDATE "Enable DOC scan-level IRQ acknowledgement" ON)
if(CEIMGS_DOC_IRQ_CANDIDATE)
    target_compile_definitions(ceimgs_game PRIVATE CEIMGS_DOC_IRQ_CANDIDATE=1)
endif()
set(CEIMGS_DOC_MASTER_LEVEL "15" CACHE STRING "Relative mono output level (0..15; 15 retains accepted mix)")
if(NOT CEIMGS_DOC_MASTER_LEVEL MATCHES "^([0-9]|1[0-5])$")
    message(FATAL_ERROR "CEIMGS_DOC_MASTER_LEVEL must be an integer from 0 to 15")
endif()
target_compile_definitions(ceimgs_game PRIVATE CEIMGS_DOC_MASTER_LEVEL=${CEIMGS_DOC_MASTER_LEVEL})
option(CEIMGS_DOC_RAW_WAVE_LEVELS "Bypass port-only heartbeat/hurt/landing volume reductions" ON)
if(CEIMGS_DOC_RAW_WAVE_LEVELS)
    target_compile_definitions(ceimgs_game PRIVATE CEIMGS_DOC_RAW_WAVE_LEVELS=1)
endif()
set(CEIMGS_DOC_MUSIC_VOLUME "128" CACHE STRING "Music note start volume (0..255; 128 is listening-accepted)")
if(NOT CEIMGS_DOC_MUSIC_VOLUME MATCHES "^(0|[1-9][0-9]?[0-9]?)$")
    message(FATAL_ERROR "CEIMGS_DOC_MUSIC_VOLUME must be a decimal integer from 0 to 255")
endif()
if(CEIMGS_DOC_MUSIC_VOLUME GREATER 255)
    message(FATAL_ERROR "CEIMGS_DOC_MUSIC_VOLUME must be <= 255")
endif()
target_compile_definitions(ceimgs_game PRIVATE CEIMGS_DOC_MUSIC_VOLUME=${CEIMGS_DOC_MUSIC_VOLUME})
option(CEIMGS_DOC_STEREO "Start in ENHANCED stereo sound mode" ON)
option(CEIMGS_DOC_STEREO_TRACE "Log pre-clipping per-slot stereo diagnostics (temporary investigation)" OFF)
if(CEIMGS_DOC_STEREO_TRACE)
    target_compile_definitions(ceimgs_game PRIVATE CEIMGS_DOC_STEREO_TRACE=1)
endif()

target_include_directories(ceimgs_game PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/ceimgs"
    "${CMAKE_CURRENT_SOURCE_DIR}/platform"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/bosses"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/audio"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/ending"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/player"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/frontend"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/hud"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/camera"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/rendering"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/session"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/encounters"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/protection"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/resources"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/rng"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/dcb"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/projectiles"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/hazards"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/mechanics"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src/progression"
    "${CMAKE_CURRENT_SOURCE_DIR}/apple_iigs/src"
)
if(MSVC)
    target_compile_options(ceimgs_game PRIVATE /W4 /WX)
else()
    target_compile_options(ceimgs_game PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

option(CEIMGS_LINK_MAP "Generate an MSVC production link map for reachability research" OFF)
if(WIN32)
    set(_ceimgs_default_icon "")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/CeimGS.ico")
        set(_ceimgs_default_icon "${CMAKE_CURRENT_SOURCE_DIR}/CeimGS.ico")
    endif()
    set(CEIMGS_ICON_FILE "${_ceimgs_default_icon}" CACHE FILEPATH "Private CeimGS Windows ICO artwork")
    add_executable(CeimGS WIN32
        ceimgs/platform_win32.c
        platform/rastan_win_shr_decoder.c
    )
    if(CEIMGS_ICON_FILE)
        if(NOT EXISTS "${CEIMGS_ICON_FILE}")
            message(FATAL_ERROR "CeimGS icon does not exist: ${CEIMGS_ICON_FILE}")
        endif()
        enable_language(RC)
        file(TO_CMAKE_PATH "${CEIMGS_ICON_FILE}" CEIMGS_ICON_PATH)
        configure_file(ceimgs/app.rc.in "${CMAKE_CURRENT_BINARY_DIR}/ceimgs.rc" @ONLY)
        set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/ceimgs.rc"
            PROPERTIES OBJECT_DEPENDS "${CEIMGS_ICON_FILE}")
        target_sources(CeimGS PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/ceimgs.rc")
        target_compile_definitions(CeimGS PRIVATE CEIMGS_HAS_ICON=1)
    endif()
    target_include_directories(CeimGS PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/platform")
    target_link_libraries(CeimGS PRIVATE ceimgs_game user32 gdi32 shell32 winmm dwmapi)
    if(CEIMGS_DOC_STEREO)
        target_compile_definitions(CeimGS PRIVATE CEIMGS_DOC_STEREO=1)
    endif()
    if(MINGW)
        target_link_options(CeimGS PRIVATE -municode -static)
    endif()
    if(MSVC)
        target_compile_options(CeimGS PRIVATE /W4 /WX)
        if(CEIMGS_LINK_MAP)
            target_link_options(CeimGS PRIVATE "/MAP:${CMAKE_CURRENT_BINARY_DIR}/CeimGS-$<CONFIG>.map")
        endif()
    else()
        target_compile_options(CeimGS PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endif()

# Windows desktop packaging is deliberately independent of the C game graph.
# The Manager uses the verified M5.01 ProDOS extractor and PyInstaller; no
# original commercial game resources are bundled. Do not make a normal game
# build depend on a Python installation or internet access.
if(WIN32)
    # Track the actual EXE as a build output, not an always-run custom target.
    # $<TARGET_FILE_DIR:CeimGS> cannot be used in OUTPUT (target-dependent
    # generator expressions are not allowed there). With the existing default
    # runtime output layout, these are the same directories for single- and
    # multi-config generators.
    if(CMAKE_CONFIGURATION_TYPES)
        set(_ceimgs_asset_manager_output_dir "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>")
    else()
        set(_ceimgs_asset_manager_output_dir "${CMAKE_CURRENT_BINARY_DIR}")
    endif()
    set(_ceimgs_asset_manager_exe
        "${_ceimgs_asset_manager_output_dir}/CeimGS-AssetManager.exe")

    set(_ceimgs_asset_icon_args)
    set(_ceimgs_asset_icon_dep)
    if(CEIMGS_ICON_FILE)
        list(APPEND _ceimgs_asset_icon_args -IconFile "${CEIMGS_ICON_FILE}")
        list(APPEND _ceimgs_asset_icon_dep "${CEIMGS_ICON_FILE}")
    endif()
    add_custom_command(
        OUTPUT "${_ceimgs_asset_manager_exe}"
        COMMAND powershell.exe -NoProfile -ExecutionPolicy Bypass -File
                "${CMAKE_CURRENT_SOURCE_DIR}/ceimgs/tools/build_asset_manager.ps1"
                -OutputDirectory "${_ceimgs_asset_manager_output_dir}" ${_ceimgs_asset_icon_args}
        DEPENDS
                ${_ceimgs_asset_icon_dep}
                "${CMAKE_CURRENT_SOURCE_DIR}/ceimgs/tools/build_asset_manager.ps1"
                "${CMAKE_CURRENT_SOURCE_DIR}/ceimgs/tools/asset_manager_gui.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/ceimgs/tools/asset_manager_core.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/ceimgs/tools/extract_prodos_assets.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/ceimgs/tools/test_asset_manager_core.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/ceimgs/tools/test_extract_prodos_assets.py"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        COMMENT "Packaging standalone CeimGS Asset Manager beside CeimGS.exe"
        USES_TERMINAL
        VERBATIM
    )
    add_custom_target(CeimGSAssetManager
        DEPENDS "${_ceimgs_asset_manager_exe}"
    )

    # Select this target in Visual Studio's CMake Targets View to build both
    # production executables in the same selected CMake configuration.
    add_custom_target(CeimGSBoth
        DEPENDS CeimGS CeimGSAssetManager
    )
endif()

include(CTest)
set(RASTAN_ORIGINAL_RESOURCE_DIR "" CACHE PATH "Private original RASTAN/MAPS resource root; never committed")
if(BUILD_TESTING)
    add_executable(ceimgs_stage_tile_inspect ceimgs/tools/inspect_stage_tiles.c)
    target_link_libraries(ceimgs_stage_tile_inspect PRIVATE ceimgs_game)
    add_test(NAME ceimgs_stage_tile_address COMMAND ceimgs_stage_tile_inspect --self-test)
    add_executable(ceimgs_doc_phase_test ceimgs/tests/test_doc_phase.c)
    target_link_libraries(ceimgs_doc_phase_test PRIVATE ceimgs_game)
    add_test(NAME ceimgs_doc_phase COMMAND ceimgs_doc_phase_test)
    add_executable(ceimgs_doc_volume_test ceimgs/tests/test_doc_volume.c)
    target_link_libraries(ceimgs_doc_volume_test PRIVATE ceimgs_game)
    add_test(NAME ceimgs_doc_volume COMMAND ceimgs_doc_volume_test)
    add_executable(ceimgs_doc_irq_test ceimgs/tests/test_doc_irq.c)
    target_link_libraries(ceimgs_doc_irq_test PRIVATE ceimgs_game)
    add_test(NAME ceimgs_doc_irq COMMAND ceimgs_doc_irq_test)
    add_executable(ceimgs_doc_streaming_test ceimgs/tests/test_doc_streaming.c)
    target_link_libraries(ceimgs_doc_streaming_test PRIVATE ceimgs_game)
    add_test(NAME ceimgs_doc_streaming COMMAND ceimgs_doc_streaming_test)
    add_executable(ceimgs_doc_output_test ceimgs/tests/test_doc_output.c)
    target_link_libraries(ceimgs_doc_output_test PRIVATE ceimgs_game)
    add_test(NAME ceimgs_doc_output COMMAND ceimgs_doc_output_test)
    add_executable(ceimgs_doc_production_test ceimgs/tests/test_doc_production.c)
    target_link_libraries(ceimgs_doc_production_test PRIVATE ceimgs_game)
    add_test(NAME ceimgs_doc_production COMMAND ceimgs_doc_production_test)
    add_executable(ceimgs_caption_ticker_test
        ceimgs/tests/test_caption_ticker.c)
    target_include_directories(ceimgs_caption_ticker_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/ceimgs")
    add_test(NAME ceimgs_caption_ticker
        COMMAND ceimgs_caption_ticker_test)
    add_executable(ceimgs_fullscreen_viewport_test
        ceimgs/tests/test_fullscreen_viewport.c)
    target_include_directories(ceimgs_fullscreen_viewport_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/ceimgs")
    add_test(NAME ceimgs_fullscreen_viewport
        COMMAND ceimgs_fullscreen_viewport_test)
    add_executable(ceimgs_highscore_storage_test
        ceimgs/tests/test_highscore_storage.c)
    target_link_libraries(ceimgs_highscore_storage_test PRIVATE ceimgs_game)
    add_test(NAME ceimgs_highscore_storage COMMAND ceimgs_highscore_storage_test)
    add_executable(ceimgs_production_frontend_test
        ceimgs/tests/test_production_frontend.c
    )
    target_link_libraries(ceimgs_production_frontend_test PRIVATE ceimgs_game)
    add_executable(ceimgs_production_resources_test ceimgs/tests/test_production_resources.c)
    target_link_libraries(ceimgs_production_resources_test PRIVATE ceimgs_game)
    add_test(NAME ceimgs_production_resources COMMAND ceimgs_production_resources_test)
    if(RASTAN_ORIGINAL_RESOURCE_DIR)
        add_test(NAME ceimgs_production_retail_resources
            COMMAND ceimgs_production_resources_test "${RASTAN_ORIGINAL_RESOURCE_DIR}")
    endif()
    add_executable(ceimgs_production_two_player_test ceimgs/tests/test_production_two_player.c)
    target_link_libraries(ceimgs_production_two_player_test PRIVATE ceimgs_game)
    if(RASTAN_ORIGINAL_RESOURCE_DIR)
        add_test(NAME ceimgs_production_two_player
            COMMAND ceimgs_production_two_player_test "${RASTAN_ORIGINAL_RESOURCE_DIR}")
    endif()
    add_test(NAME ceimgs_production_frontend
             COMMAND ceimgs_production_frontend_test)
endif()


