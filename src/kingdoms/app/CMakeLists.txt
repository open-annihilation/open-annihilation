# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms game runtime: the options it honours, the archive mount, the
# main menu, its background picture and its controls drawn into the frame and
# presented in a window through the shell's renderer host, the extension
# table, and what this start cannot do. It registers its start, so
# open-annihilation --game kingdoms runs it (cmake/OaGameStarts.cmake). A
# build without the platform layer opens no window (src/window_none.cpp), and
# no screen of Open Annihilation's over the game (src/runtime_game_surface_none.cpp).
if(OA_BUILD_PLATFORM)
  add_library(oa-kingdoms-app src/runtime.cpp src/extensions.cpp src/menu_controls.cpp
    src/demo.cpp src/menu_input.cpp src/input_script.cpp src/window.cpp src/window_events.cpp
    src/library_offers.cpp src/runtime_game_surface.cpp src/screen_keys.cpp src/classic_fonts.cpp
    src/runtime_fark.cpp)
else()
  add_library(oa-kingdoms-app src/runtime.cpp src/extensions.cpp src/menu_controls.cpp
    src/demo.cpp src/menu_input.cpp src/input_script.cpp src/window_none.cpp
    src/runtime_game_surface_none.cpp src/runtime_fark_none.cpp)
endif()
# The runtime's jobs, one file each, as the other game's runtime is split.
target_sources(oa-kingdoms-app PRIVATE src/runtime_startup.cpp src/runtime_present.cpp
  src/runtime_events.cpp src/runtime_campaign.cpp src/runtime_frontend_host.cpp
  src/runtime_skirmish_host.cpp src/runtime_skirmish_start.cpp src/runtime_match_menus.cpp
  src/runtime_installed_options.cpp src/menu_marks.cpp src/runtime_first_run.cpp src/runtime_screen_size.cpp
  src/runtime_notices.cpp src/runtime_lifecycle.cpp
  src/runtime_save_chooser.cpp
  src/runtime_endgame.cpp src/runtime_recordings.cpp src/runtime_netgame.cpp
  src/runtime_play_host.cpp src/runtime_touch.cpp src/runtime_pad.cpp src/runtime_language.cpp src/language_fonts.cpp
  src/runtime_map_side_check.cpp)
# The battle's own jobs: match_*.cpp binds the simulation, and each runtime_*.cpp
# does the job of the other game's file of that name.
target_sources(oa-kingdoms-app PRIVATE src/match_setup.cpp src/match_story.cpp src/match_scenario.cpp src/match_load.cpp
  src/match_unit_hooks.cpp src/match_models.cpp src/match_sound.cpp src/match_ground.cpp
  src/match_paths.cpp src/match_orders.cpp src/match_construction.cpp src/match_ground_order.cpp
  src/match_feature_orders.cpp
  src/match_owner_stream.cpp src/match_death.cpp src/match_victory.cpp src/match_playback.cpp
  src/match_start.cpp src/match_start_world.cpp src/match_start_services.cpp
  src/match_start_terrain.cpp src/match_start_session.cpp
  src/match_fixed_view.cpp src/match_sides.cpp src/match_live.cpp src/match_aims.cpp src/match_watch.cpp src/runtime_effects.cpp
  src/runtime_radar.cpp src/runtime_pointer_roles.cpp src/runtime_match_render.cpp
  src/runtime_order_overlays.cpp src/runtime_hud.cpp src/runtime_messages.cpp
  src/runtime_console.cpp src/runtime_saveload.cpp src/runtime_loading.cpp
  src/runtime_checks.cpp src/runtime_pointer.cpp src/runtime_hotkeys.cpp
  src/runtime_camera.cpp
  src/runtime_match_view.cpp src/runtime_mutators.cpp src/runtime_frame_stats.cpp)
# The performance statistics are written in the interface's own fonts.
target_link_libraries(oa-kingdoms-app PRIVATE oa-app-shell-frame-stats-text oa-ui-display-layout
  oa-ui-decoded)
target_sources(oa-kingdoms-app PRIVATE src/game_sound.cpp src/menu_panels.cpp src/lan.cpp src/campaign.cpp src/campaign_restore.cpp src/campaign_save.cpp src/cinema.cpp src/loading.cpp src/terrain.cpp src/match_terrain.cpp
  src/saved_units.cpp src/gauge_images.cpp src/seat_picture.cpp src/match_types.cpp src/match_motion.cpp src/match_trace.cpp
  src/leader_board.cpp src/widget_desk.cpp src/battle_message.cpp src/network_box.cpp src/diplomacy.cpp src/control_box.cpp src/unit_info_box.cpp src/match_display.cpp src/match_picture.cpp src/match_turned.cpp src/renderer_ladder.cpp src/match_walk.cpp src/match_keys.cpp src/map_features.cpp src/match_shroud.cpp src/match_radar.cpp)
target_sources(oa-kingdoms-app PRIVATE src/match_end.cpp
  src/brain_order.cpp src/brain_play.cpp src/pad_menus.cpp)
add_library(oa::kingdoms::app ALIAS oa-kingdoms-app)
target_include_directories(oa-kingdoms-app PUBLIC include)

# Public headers of the Kingdoms app, linked by oa-kingdoms-app-extension so
# extensions reach oa/kingdoms/app/extension.hpp without linking oa-kingdoms-app.
add_library(oa-kingdoms-app-headers INTERFACE)
add_library(oa::kingdoms::app::headers ALIAS oa-kingdoms-app-headers)
target_include_directories(oa-kingdoms-app-headers INTERFACE include)
target_compile_features(oa-kingdoms-app-headers INTERFACE cxx_std_20)
target_link_libraries(oa-kingdoms-app PUBLIC oa-platform-screen-reader oa-app-shell-game oa-app-shell-language-packs oa-app-battle-card oa-kingdoms-sim-brains oa-kingdoms-session-demo
  oa-data-mutators oa-app-mutators-memory oa-netgame-room-loadout oa-formats-hpi oa-formats-gui
  oa-kingdoms-ui-gui oa-kingdoms-ui-screens-skirmish oa-kingdoms-ui-screens-mainmenu
  oa-kingdoms-ui-text oa-kingdoms-ui-touch oa-kingdoms-present-model oa-kingdoms-present-scene
  oa-kingdoms-media-video oa-kingdoms-ui-screens-options
  PRIVATE oa-formats-tsf oa-formats-jpeg oa-formats-png oa-platform-text-font oa-formats-flash3 oa-platform-shims oa-platform-preferences
  oa-options oa-ui-key-bindings oa-ui-settings oa-ui-game-switch oa-ui-game-picker oa-ui-engine-settings oa-ui-kit oa-kingdoms-ui-shell oa-kingdoms-present-output oa-kingdoms-present-surface
  oa-formats-gaf oa-formats-fnt oa-kingdoms-present-palette oa-present-drawing oa-present-picture-captions oa-kingdoms-present-blit
  oa-kingdoms-ui-screens-ingame-menus oa-ui-pad-controls
  oa-app-automation-input oa-formats-json oa-base-threads oa-kingdoms-core-ui oa-media-movie-surface
  oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-multiplayer oa-app-shell-user-folder
  oa-app-shell-web-address oa-app-shell-window-icon oa-platform-game-installs
  oa-app-shell-settings-store oa-app-shell-graphics-packs oa-app-shell-render-policy
  oa-kingdoms-ui-frontend oa-kingdoms-ui-frontend-players oa-kingdoms-netgame-lobby oa-kingdoms-ui-text oa-formats-ota oa-formats-crt oa-formats-tnt oa::formats::tdf
  oa-kingdoms-ui-screens-loadsave
  oa-kingdoms-platform oa-kingdoms-data-campaign oa-kingdoms-data-languages
  oa-kingdoms-data-mods
  oa-kingdoms-ui-language
  oa-data-languages
  oa-kingdoms-data-campaign-runtime oa-data-campaign-file oa-kingdoms-data-persist oa-data-saves
  oa-data-mutator-library oa-data-key-library oa-data-input-actions
  oa-ui-brain-picker oa-ui-screen-registry oa-data-mod-profile
  oa-app-shell-battle-camera oa-app-shell-frame oa-app-shell-script-save
  oa-app-shell-frame-conversion oa-present-output
  oa-kingdoms-ui-screens-endgame
  oa-kingdoms-ui-screens-movies oa-audio-output
  oa-kingdoms-ui-screens-dialogs
  oa-kingdoms-ui-screens-campaign
  oa-kingdoms-ui-ingame-menus
  oa-kingdoms-data-defs-ai oa-kingdoms-data-defs-canbuild oa-kingdoms-data-defs-movement
  oa-kingdoms-present-terrain oa-kingdoms-present-terrain-cache oa-present-gpu-world oa-present-model-binding
  oa-app-shell-picture-replacements
  oa-present-materials oa-app-package-install oa-formats-graphics-pack
  oa-formats-palette-sets oa-kingdoms-data-defs-sides
  oa-kingdoms-data-defs-units oa-kingdoms-data-content-digest oa-kingdoms-data-defs-features oa-kingdoms-sim-core
  oa-kingdoms-ui-hud oa-kingdoms-ui-screens-hud
  oa-kingdoms-ui-console oa-kingdoms-data-defs-sounds oa-kingdoms-audio-music
  oa-kingdoms-present-effects oa-kingdoms-data-defs-effects oa-kingdoms-audio-sound
  oa::sim::ai_shared oa::sim::particles_shared oa-base-geometry oa-base-game-math oa-kingdoms-sim-health
  oa-base-text oa-kingdoms-sim-orders oa-kingdoms-sim-movement
  oa-kingdoms-present-view oa-kingdoms-sim-combat oa-kingdoms-sim-script
  oa-kingdoms-media-video oa-kingdoms-sim-map oa-kingdoms-sim-scenario oa-kingdoms-sim-economy
  oa-kingdoms-netgame-lobby oa-kingdoms-netgame-records oa-kingdoms-netgame-launch oa-kingdoms-netgame-match-status
  oa-netgame-match-records
  oa-kingdoms-netgame-control oa-kingdoms-netgame-session
  oa-netgame-socket oa-netgame-recorder-commands oa-kingdoms-netgame-transport oa-kingdoms-session-recording
  oa-kingdoms-session-recorder oa-data-replays
  oa-kingdoms-core-net oa-kingdoms-sim-ai
  oa::data::mission_bind oa-base-fnv1a oa-base-sha256 oa-base-bytes oa-sim-trace-stream
  oa-kingdoms-sim-features-placement oa-kingdoms-present-core oa-sim-occupancy-shared oa-sim-sight oa-sim-feature-lists oa-kingdoms-sim-visibility
  oa-kingdoms-sim-spells
  oa-data-limits
  oa-app-brain-match oa-app-brain-package oa-sim-brains oa-data-brain-library
  oa-formats-oamut
  oa-ui-first-run oa-app-content oa-app-content-maps oa-data-map-pack oa-app-update)
if(OA_BUILD_PLATFORM)
  target_sources(oa-kingdoms-app PRIVATE src/score.cpp src/runtime_setup_pickers.cpp)
  target_compile_definitions(oa-kingdoms-app PRIVATE OA_KINGDOMS_AUDIO)
  target_link_libraries(oa-kingdoms-app PRIVATE oa-audio-sdl oa-kingdoms-data-defs-misc
    oa-present-card-scene oa-app-card-executor oa-base-float-precision
    oa-app-shell-render-host oa-app-shell-card-picture oa-ui-engine-settings oa-app-shell-folder-open oa-app-shell-web-link oa-app-shell-user-folder
    oa-platform-display-modes-sdl oa-platform-render-probe oa-app-automation-device-events oa-app-automation-endpoint oa-platform-screen-reader
    oa-app-shell-window-surface oa-app-shell-screen oa-app-shell-game-window oa-app-shell-acceleration oa-ui-paint oa-ui-kit
    oa-app-shell-capture oa-app-shell-hardware-cursor oa-app-shell-game-surface oa-app-shell-settings-services oa-app-shell-window-services
    oa-app-shell-package-session oa-ui-oa-layer oa-ui-library oa-ui-replay-shelf oa-app-content-replays oa-ui-display-layout oa-ui-touch-hud SDL3::SDL3)
endif()
target_compile_features(oa-kingdoms-app PUBLIC cxx_std_20)
target_compile_definitions(oa-kingdoms-app PRIVATE "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\"")
if(TARGET oa-app-engine-build)
  add_dependencies(oa-kingdoms-app oa-app-engine-build)
  target_include_directories(oa-kingdoms-app PRIVATE "${oa_engine_build_dir}")
endif()
oa_add_game_start(kingdoms LIBRARY oa-kingdoms-app
  START oa::kingdoms::app::start_program HEADER oa/kingdoms/app/start.hpp
  UNIT_LIMITS oa::kingdoms::app::unit_limits
  HOOKS oa::app::game_files::kingdoms_start_hooks HOOKS_LIBRARY oa-app-kingdoms-files
  HOOKS_HEADER oa/app/kingdoms_start.hpp)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-app-map-side-test tests/map_side_test.cpp)
  target_include_directories(oa-kingdoms-app-map-side-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-map-side-test PRIVATE oa-kingdoms-app oa-data-limits
    oa-kingdoms-sim-scenario oa-kingdoms-sim-features-placement oa-kingdoms-present-core
    oa-formats-tnt oa-kingdoms-data-defs-features oa-test-support)
  add_test(NAME kingdoms-app-map-side COMMAND oa-kingdoms-app-map-side-test)

  add_executable(oa-kingdoms-app-map-bits-test tests/map_bits_test.cpp)
  target_include_directories(oa-kingdoms-app-map-bits-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-map-bits-test PRIVATE oa-kingdoms-app
    oa-kingdoms-netgame-records oa-kingdoms-sim-scenario oa-kingdoms-sim-features-placement
    oa-kingdoms-present-core oa-formats-tnt oa-kingdoms-data-defs-features oa-test-support
    oa-options)
  add_test(NAME kingdoms-map-bits COMMAND oa-kingdoms-app-map-bits-test)

  add_executable(oa-kingdoms-app-saved-units-test tests/saved_units_test.cpp)
  target_include_directories(oa-kingdoms-app-saved-units-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-saved-units-test PRIVATE oa-kingdoms-app
    oa-kingdoms-data-persist oa-kingdoms-sim-core oa-kingdoms-sim-ai
    oa-kingdoms-sim-orders oa-kingdoms-sim-script oa-test-support oa-options)
  add_test(NAME kingdoms-app-saved-units COMMAND oa-kingdoms-app-saved-units-test)
  add_executable(oa-kingdoms-app-campaign-save-test tests/campaign_save_test.cpp)
  target_include_directories(oa-kingdoms-app-campaign-save-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-campaign-save-test PRIVATE oa-kingdoms-app
    oa-kingdoms-data-persist oa-kingdoms-sim-features-placement oa-kingdoms-ui-hud
    oa-data-mission-bind oa-data-saves oa-app-shell-script-save
    oa-kingdoms-sim-script oa-kingdoms-sim-scenario oa-kingdoms-sim-core oa-kingdoms-sim-ai
    oa-kingdoms-sim-orders oa-kingdoms-sim-combat oa-kingdoms-present-view oa-kingdoms-sim-movement oa-kingdoms-ui-ingame-menus
    oa-test-support oa-options)
  add_test(NAME kingdoms-app-campaign-save COMMAND oa-kingdoms-app-campaign-save-test)
  add_executable(oa-kingdoms-app-mutator-save-test tests/mutator_save_test.cpp)
  target_include_directories(oa-kingdoms-app-mutator-save-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-mutator-save-test PRIVATE oa-kingdoms-app
    oa-kingdoms-data-persist oa-kingdoms-sim-features-placement oa-kingdoms-ui-hud
    oa-data-mission-bind oa-data-saves oa-kingdoms-sim-scenario oa-kingdoms-sim-core
    oa-kingdoms-present-view oa-test-support oa-options)
  add_test(NAME kingdoms-app-mutator-save COMMAND oa-kingdoms-app-mutator-save-test)
  add_executable(oa-kingdoms-app-match-mutators-test tests/match_mutators_test.cpp)
  target_include_directories(oa-kingdoms-app-match-mutators-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-mutators-test PRIVATE oa-kingdoms-app
    oa-kingdoms-ui-frontend oa-kingdoms-ui-gui oa-kingdoms-ui-screens-campaign
    oa-kingdoms-ui-screens-loadsave oa-kingdoms-ui-screens-multiplayer
    oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-ingame-menus
    oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-movies oa-kingdoms-ui-shell
    oa-kingdoms-data-campaign oa-data-campaign-file oa-kingdoms-sim-scenario
    oa-kingdoms-sim-ai oa-kingdoms-sim-map oa-kingdoms-data-persist oa-data-save-bank
    oa-data-mutators oa-data-saves
    oa-formats-gui oa-formats-hpi oa-formats-ota oa-formats-tnt oa-audio-output
    oa-app-automation-input oa-ui-key-bindings oa-ui-first-run oa-ui-settings oa-platform-display-modes
    oa-platform-shims oa-platform-preferences oa-kingdoms-present-surface oa-base-bytes
    oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-app-match-mutators-data COMMAND oa-kingdoms-app-match-mutators-test)
  oa_kingdoms_game_data_tests(kingdoms-app-match-mutators-data)
  set_tests_properties(kingdoms-app-match-mutators-data PROPERTIES TIMEOUT 900)
  set_property(TEST kingdoms-app-match-mutators-data APPEND PROPERTY ENVIRONMENT
    "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")

  add_executable(oa-kingdoms-app-brain-order-test tests/brain_order_queue_test.cpp)
  target_link_libraries(oa-kingdoms-app-brain-order-test PRIVATE oa-kingdoms-app
    oa-kingdoms-sim-orders oa-kingdoms-core-game oa-kingdoms-core-unit
    oa-test-support oa-options)
  add_test(NAME kingdoms-app-brain-order COMMAND oa-kingdoms-app-brain-order-test)

  add_executable(oa-kingdoms-app-brain-play-test tests/brain_play_test.cpp)
  target_link_libraries(oa-kingdoms-app-brain-play-test PRIVATE oa-kingdoms-app
    oa-kingdoms-sim-orders oa-kingdoms-core-game oa-kingdoms-core-unit oa-base-sha256
    oa-test-support oa-options)
  add_test(NAME kingdoms-app-brain-play COMMAND oa-kingdoms-app-brain-play-test)

  # The publish helpers are header-only. This test compiles them; the played
  # brain test stays in the shared module and does not include a game header.
  add_executable(oa-kingdoms-app-brain-publish-test tests/brain_publish_test.cpp)
  target_include_directories(oa-kingdoms-app-brain-publish-test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
  target_link_libraries(oa-kingdoms-app-brain-publish-test PRIVATE oa-sim-brains
    oa-kingdoms-core-game oa-kingdoms-core-unit oa-kingdoms-core-combat
    oa-test-support oa-options)
  add_test(NAME kingdoms-app-brain-publish COMMAND oa-kingdoms-app-brain-publish-test)

  add_executable(oa-kingdoms-app-campaign-restore-test tests/campaign_restore_test.cpp)
  target_include_directories(oa-kingdoms-app-campaign-restore-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-campaign-restore-test PRIVATE oa-kingdoms-app
    oa-kingdoms-data-persist oa-kingdoms-present-view oa-kingdoms-sim-features-placement
    oa-kingdoms-platform
    oa-kingdoms-sim-scenario oa-test-support oa-options)
  add_test(NAME kingdoms-app-campaign-restore COMMAND oa-kingdoms-app-campaign-restore-test)
  add_executable(oa-kingdoms-app-match-types-test tests/match_types_test.cpp)
  target_include_directories(oa-kingdoms-app-match-types-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-types-test PRIVATE oa-kingdoms-app
    oa-kingdoms-data-defs-canbuild oa-kingdoms-present-model oa-kingdoms-sim-script
    oa-formats-hpi oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-app-match-types-data COMMAND oa-kingdoms-app-match-types-test)
  oa_kingdoms_game_data_tests(kingdoms-app-match-types-data)

  add_executable(oa-kingdoms-app-picture-pace-test tests/picture_pace_test.cpp)
  target_include_directories(oa-kingdoms-app-picture-pace-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-picture-pace-test PRIVATE oa-kingdoms-app oa-kingdoms-ui-hud
    oa-kingdoms-present-model oa-kingdoms-media-video oa-test-support oa-options)
  add_test(NAME kingdoms-app-picture-pace COMMAND oa-kingdoms-app-picture-pace-test)
  add_executable(oa-kingdoms-app-match-motion-test tests/match_motion_test.cpp)
  target_include_directories(oa-kingdoms-app-match-motion-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-motion-test PRIVATE oa-kingdoms-app oa-kingdoms-platform
    oa-formats-ota oa-formats-tnt oa-kingdoms-ui-frontend oa-kingdoms-sim-scenario
    oa-kingdoms-sim-core oa-kingdoms-sim-ai oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-app-match-motion COMMAND oa-kingdoms-app-match-motion-test)
  add_executable(oa-kingdoms-app-flying-repair-test tests/flying_repair_test.cpp)
  # The battle's own header includes every module the game library links.
  target_include_directories(oa-kingdoms-app-flying-repair-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_link_libraries(oa-kingdoms-app-flying-repair-test PRIVATE oa-kingdoms-app
    oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-app-flying-repair COMMAND oa-kingdoms-app-flying-repair-test)
  add_executable(oa-kingdoms-app-display-clock-test tests/display_clock_test.cpp)
  target_include_directories(oa-kingdoms-app-display-clock-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_link_libraries(oa-kingdoms-app-display-clock-test PRIVATE oa-kingdoms-app
    oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-app-display-clock COMMAND oa-kingdoms-app-display-clock-test)
  add_executable(oa-kingdoms-app-viewed-poses-test tests/viewed_poses_test.cpp)
  target_include_directories(oa-kingdoms-app-viewed-poses-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_link_libraries(oa-kingdoms-app-viewed-poses-test PRIVATE oa-kingdoms-app
    oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-app-viewed-poses COMMAND oa-kingdoms-app-viewed-poses-test)
  add_executable(oa-kingdoms-app-undrawn-battle-test tests/undrawn_battle_test.cpp)
  target_include_directories(oa-kingdoms-app-undrawn-battle-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_link_libraries(oa-kingdoms-app-undrawn-battle-test PRIVATE oa-kingdoms-app
    oa-kingdoms-present-effects oa-kingdoms-sim-combat oa-kingdoms-sim-features-placement
    oa-base-game-math
    oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-app-undrawn-battle COMMAND oa-kingdoms-app-undrawn-battle-test)
  add_executable(oa-kingdoms-app-mission-players-test tests/mission_players_test.cpp)
  target_include_directories(oa-kingdoms-app-mission-players-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_link_libraries(oa-kingdoms-app-mission-players-test PRIVATE oa-kingdoms-app
    oa-test-support oa-options)
  add_test(NAME kingdoms-app-mission-players COMMAND oa-kingdoms-app-mission-players-test)
  add_executable(oa-kingdoms-app-owner-stream-flyer-test tests/owner_stream_flyer_test.cpp)
  target_include_directories(oa-kingdoms-app-owner-stream-flyer-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-owner-stream-flyer-test PRIVATE oa-kingdoms-app
    oa-kingdoms-platform oa-formats-ota oa-formats-tnt oa-kingdoms-netgame-match-status
    oa-kingdoms-sim-core oa-kingdoms-sim-movement oa-kingdoms-sim-orders oa-base-bytes
    oa-test-support oa-options)
  add_test(NAME kingdoms-owner-stream-flyer COMMAND oa-kingdoms-app-owner-stream-flyer-test)
  add_executable(oa-kingdoms-app-mirror-stop-test tests/mirror_stop_test.cpp)
  target_include_directories(oa-kingdoms-app-mirror-stop-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-mirror-stop-test PRIVATE oa-kingdoms-app
    oa-kingdoms-platform oa-formats-ota oa-formats-tnt oa-kingdoms-netgame-match-status
    oa-kingdoms-sim-core oa-kingdoms-sim-movement oa-kingdoms-sim-orders oa-base-bytes
    oa-test-support oa-options)
  add_test(NAME kingdoms-mirror-stop COMMAND oa-kingdoms-app-mirror-stop-test)
  add_executable(oa-kingdoms-app-match-trace-test tests/match_trace_test.cpp)
  target_include_directories(oa-kingdoms-app-match-trace-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-trace-test PRIVATE oa-kingdoms-app
    oa-kingdoms-sim-combat oa-base-bytes oa-sim-trace-stream oa-test-support oa-options)
  add_test(NAME kingdoms-app-match-trace COMMAND oa-kingdoms-app-match-trace-test)
  add_executable(oa-kingdoms-app-seat tests/prepare_seat_test.cpp)
  target_include_directories(oa-kingdoms-app-seat PRIVATE src)
  target_link_libraries(oa-kingdoms-app-seat PRIVATE oa-kingdoms-netgame-lobby oa-kingdoms-netgame-transport
    oa-kingdoms-core-net oa-test-support oa-options)
  add_test(NAME kingdoms-app-seat COMMAND oa-kingdoms-app-seat)
  add_executable(oa-kingdoms-app-loading tests/loading_test.cpp)
  target_include_directories(oa-kingdoms-app-loading PRIVATE src)
  target_link_libraries(oa-kingdoms-app-loading PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  add_test(NAME kingdoms-app-loading COMMAND oa-kingdoms-app-loading)
  add_executable(oa-kingdoms-app-capture-test tests/capture_room_test.cpp)
  target_include_directories(oa-kingdoms-app-capture-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-capture-test PRIVATE
    oa-kingdoms-app oa-kingdoms-media-video oa-kingdoms-netgame-lobby oa-netgame
    oa-kingdoms-session-recording oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-ui-multiplayer-capture COMMAND oa-kingdoms-app-capture-test)
  oa_kingdoms_corpus_tests(kingdoms-ui-multiplayer-capture)
  add_executable(oa-kingdoms-app-playback-test tests/playback_test.cpp)
  target_include_directories(oa-kingdoms-app-playback-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-playback-test PRIVATE
    oa-kingdoms-app oa-kingdoms-session-demo oa-kingdoms-platform oa-kingdoms-ui-frontend
    oa-kingdoms-sim-combat oa-kingdoms-sim-core oa-kingdoms-sim-scenario oa-kingdoms-netgame-match-status
    oa-formats-ota oa-formats-tnt oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-app-playback COMMAND oa-kingdoms-app-playback-test)
  # The room-less check reads the match's own records, which are private to the application.
  target_include_directories(oa-kingdoms-app-playback-test PRIVATE
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  add_test(NAME kingdoms-app-playback-roomless COMMAND oa-kingdoms-app-playback-test roomless)
  add_test(NAME kingdoms-app-playback-relay COMMAND oa-kingdoms-app-playback-test relay)
  add_test(NAME kingdoms-app-playback-refused COMMAND oa-kingdoms-app-playback-test refused)
  add_test(NAME kingdoms-app-playback-speed COMMAND oa-kingdoms-app-playback-test speed)
  add_test(NAME kingdoms-app-playback-notice COMMAND oa-kingdoms-app-playback-test notice)
  add_test(NAME kingdoms-app-playback-departure COMMAND oa-kingdoms-app-playback-test departure)
  foreach(oa_playback_test kingdoms-app-playback kingdoms-app-playback-relay
          kingdoms-app-playback-refused kingdoms-app-playback-speed kingdoms-app-playback-notice
          kingdoms-app-playback-departure kingdoms-app-playback-roomless)
    oa_kingdoms_corpus_tests(${oa_playback_test})
    oa_kingdoms_game_data_tests(${oa_playback_test})
  endforeach()
  add_executable(oa-kingdoms-app-room-chat-test tests/room_chat_test.cpp)
  target_include_directories(oa-kingdoms-app-room-chat-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_link_libraries(oa-kingdoms-app-room-chat-test PRIVATE
    oa-kingdoms-app oa-kingdoms-app-multiplayer-fixture oa-kingdoms-netgame-lobby oa-netgame
    oa-kingdoms-session-recording oa-kingdoms-platform oa-kingdoms-ui-screens-loadsave
    oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-screens-options
    oa-kingdoms-ui-screens-ingame-menus oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-movies
    oa-kingdoms-ui-shell oa-kingdoms-ui-frontend oa-kingdoms-present-surface
    oa-kingdoms-sim-scenario oa-kingdoms-data-campaign oa-data-campaign-file
    oa-app-automation-input oa-audio-output oa-ui-key-bindings oa-ui-first-run oa-ui-settings oa-ui-kit
    oa-formats-gui oa-formats-hpi oa-formats-ota oa-formats-tnt
    oa-platform-display-modes oa-platform-shims oa-platform-preferences oa-base-bytes
    oa-test-game-data oa-test-support oa-options)
  if(OA_BUILD_PLATFORM)
    target_link_libraries(oa-kingdoms-app-room-chat-test PRIVATE
      oa-app-shell-render-host oa-app-render-pattern oa-app-shell-web-address)
    target_compile_definitions(oa-kingdoms-app-room-chat-test PRIVATE OA_TEST_WEB_LINKS)
  endif()
  add_test(NAME kingdoms-room-chat COMMAND oa-kingdoms-app-room-chat-test)
  oa_kingdoms_corpus_tests(kingdoms-room-chat)
  add_executable(oa-kingdoms-app-room-team-password-test tests/room_team_password_test.cpp)
  target_include_directories(oa-kingdoms-app-room-team-password-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-room-team-password-test PRIVATE
    oa-kingdoms-app oa-kingdoms-app-multiplayer-fixture oa-kingdoms-netgame-lobby
    oa-kingdoms-netgame-session oa-netgame oa-kingdoms-session-recorder oa-kingdoms-platform
    oa-kingdoms-data-languages oa-kingdoms-ui-multiplayer oa-kingdoms-ui-screens-loadsave
    oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-screens-options
    oa-kingdoms-ui-screens-ingame-menus oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-movies
    oa-kingdoms-ui-shell oa-kingdoms-ui-frontend oa-kingdoms-present-surface
    oa-kingdoms-sim-scenario oa-kingdoms-data-campaign oa-data-campaign-file
    oa-app-automation-input oa-audio-output oa-ui-key-bindings oa-ui-first-run oa-ui-settings oa-ui-kit
    oa-formats-gui oa-formats-hpi oa-formats-ota oa-formats-tnt
    oa-platform-display-modes oa-platform-shims oa-platform-preferences oa-base-bytes
    oa-test-game-data oa-test-support oa-options)
  if(OA_BUILD_PLATFORM)
    target_link_libraries(oa-kingdoms-app-room-team-password-test PRIVATE
      oa-app-shell-render-host oa-app-render-pattern)
  endif()
  add_test(NAME kingdoms-room-team-password COMMAND oa-kingdoms-app-room-team-password-test)
  oa_kingdoms_corpus_tests(kingdoms-room-team-password)
  oa_kingdoms_game_data_tests(kingdoms-room-team-password)
  add_test(NAME kingdoms-room-recording COMMAND oa-kingdoms-app-room-team-password-test recording)
  add_test(NAME kingdoms-room-recording-off COMMAND oa-kingdoms-app-room-team-password-test recording-off)
  add_test(NAME kingdoms-room-recording-named
    COMMAND oa-kingdoms-app-room-team-password-test recording-named)
  add_test(NAME kingdoms-room-recording-battle
    COMMAND oa-kingdoms-app-room-team-password-test recording-battle)
  foreach(oa_recording_test kingdoms-room-recording kingdoms-room-recording-off
          kingdoms-room-recording-named kingdoms-room-recording-battle)
    oa_kingdoms_game_data_tests(${oa_recording_test})
  endforeach()
  add_executable(oa-kingdoms-app-lan-room-test tests/lan_room_test.cpp)
  target_include_directories(oa-kingdoms-app-lan-room-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-lan-room-test PRIVATE oa-kingdoms-app oa-kingdoms-media-video
    oa-kingdoms-netgame-launch oa-kingdoms-session-recording oa-test-support oa-options)
  # Four rooms on four loopback addresses settle one battle room.
  add_test(NAME kingdoms-app-lan-room COMMAND oa-kingdoms-app-lan-room-test)
  set_tests_properties(kingdoms-app-lan-room PROPERTIES TIMEOUT 180)
  add_executable(oa-kingdoms-app-launch-rules-test tests/launch_rules_test.cpp)
  target_include_directories(oa-kingdoms-app-launch-rules-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-launch-rules-test PRIVATE oa-kingdoms-app
    oa-kingdoms-media-video oa-kingdoms-netgame-launch oa-kingdoms-ui-multiplayer
    oa-test-support oa-options)
  add_test(NAME kingdoms-app-launch-rules COMMAND oa-kingdoms-app-launch-rules-test)
  add_executable(oa-kingdoms-app-lan-control-test tests/lan_control_test.cpp)
  target_include_directories(oa-kingdoms-app-lan-control-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-lan-control-test PRIVATE oa-kingdoms-app
    oa-kingdoms-media-video oa-kingdoms-netgame-control oa-kingdoms-netgame-records
    oa-kingdoms-netgame-match-status oa-kingdoms-sim-combat oa-kingdoms-sim-core
    oa-kingdoms-sim-scenario oa-kingdoms-data-languages oa-kingdoms-present-surface
    oa-kingdoms-session-recording oa-kingdoms-ui-language oa-formats-hpi oa-base-bytes oa-test-game-data
    oa-test-support oa-options
    oa-kingdoms-ui-frontend oa-kingdoms-ui-gui oa-kingdoms-ui-screens-campaign
    oa-kingdoms-ui-screens-loadsave oa-kingdoms-ui-screens-multiplayer
    oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-ingame-menus
    oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-movies oa-kingdoms-ui-shell
    oa-kingdoms-data-campaign oa-data-campaign-file oa-kingdoms-sim-ai oa-kingdoms-sim-map
    oa-kingdoms-data-persist oa-data-save-bank oa-formats-gui oa-formats-ota
    oa-formats-tnt oa-audio-output oa-app-automation-input oa-ui-key-bindings
    oa-ui-first-run oa-ui-settings oa-platform-display-modes oa-platform-shims oa-platform-preferences
    oa-sim-trace-stream oa-kingdoms-audio-music oa-kingdoms-audio-sound)
  add_test(NAME kingdoms-app-lan-control-data COMMAND oa-kingdoms-app-lan-control-test)
  add_test(NAME kingdoms-app-lan-battle-data COMMAND oa-kingdoms-app-lan-control-test --live)
  add_test(NAME kingdoms-app-lan-fixed-data COMMAND oa-kingdoms-app-lan-control-test --fixed)
  add_test(NAME kingdoms-app-lan-loading COMMAND oa-kingdoms-app-lan-control-test --loading)
  oa_kingdoms_game_data_tests(kingdoms-app-lan-control-data kingdoms-app-lan-battle-data
    kingdoms-app-lan-fixed-data)
  oa_kingdoms_corpus_tests(kingdoms-app-lan-control-data)
  set_tests_properties(kingdoms-app-lan-control-data kingdoms-app-lan-battle-data
    kingdoms-app-lan-fixed-data kingdoms-app-lan-loading PROPERTIES TIMEOUT 180)
  add_executable(oa-kingdoms-app-match-radar-test tests/match_radar_test.cpp)
  target_include_directories(oa-kingdoms-app-match-radar-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_link_libraries(oa-kingdoms-app-match-radar-test PRIVATE oa-kingdoms-app
    oa-kingdoms-ui-hud oa-kingdoms-sim-scenario oa-kingdoms-sim-features-placement
    oa-kingdoms-data-defs-features oa-kingdoms-present-core
    oa-base-bytes oa-formats-gaf oa-formats-tnt oa-test-support oa-options)
  add_test(NAME kingdoms-app-match-radar COMMAND oa-kingdoms-app-match-radar-test)

  add_executable(oa-kingdoms-app-match-keys-test tests/match_keys_test.cpp)
  target_include_directories(oa-kingdoms-app-match-keys-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-keys-test PRIVATE oa-kingdoms-app
    oa-ui-key-bindings oa-test-support oa-options)
  add_test(NAME kingdoms-app-match-keys COMMAND oa-kingdoms-app-match-keys-test)

  add_executable(oa-kingdoms-app-battle-keys-test tests/battle_keys_test.cpp)
  target_include_directories(oa-kingdoms-app-battle-keys-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-battle-keys-test PRIVATE oa-kingdoms-app
    oa-ui-engine-settings oa-ui-library oa-ui-mutator-picker oa-ui-brain-picker oa-ui-screen-registry
    oa-ui-key-bindings oa-ui-key-editor oa-data-input-actions oa-kingdoms-ui-console
    oa-kingdoms-ui-screens-options oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-app-battle-keys COMMAND oa-kingdoms-app-battle-keys-test)
  add_test(NAME kingdoms-app-battle-keys-data
    COMMAND oa-kingdoms-app-battle-keys-test --installed)
  oa_kingdoms_game_data_tests(kingdoms-app-battle-keys-data)

  add_executable(oa-kingdoms-app-match-walk-test tests/match_walk_test.cpp)
  target_include_directories(oa-kingdoms-app-match-walk-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-walk-test PRIVATE oa-kingdoms-app
    oa-ui-key-bindings oa-kingdoms-data-defs-units oa-kingdoms-data-defs-effects oa-kingdoms-sim-scenario
    oa-kingdoms-sim-core oa-kingdoms-sim-script oa-kingdoms-sim-health
    oa-kingdoms-sim-features-placement oa-kingdoms-sim-combat oa-test-support oa-options)
  add_test(NAME kingdoms-app-match-walk COMMAND oa-kingdoms-app-match-walk-test)

  add_executable(oa-kingdoms-app-match-display-test tests/display_test.cpp)
  target_include_directories(oa-kingdoms-app-match-display-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-display-test PRIVATE oa-kingdoms-app
    oa-kingdoms-ui-hud oa-kingdoms-sim-scenario oa-kingdoms-sim-features-placement
    oa-kingdoms-data-defs-features oa-kingdoms-present-core oa-kingdoms-present-effects
    oa-base-bytes oa-formats-gaf oa-formats-tnt oa-test-support oa-options)
  add_test(NAME kingdoms-app-match-display COMMAND oa-kingdoms-app-match-display-test)

  if(OA_BUILD_PLATFORM)
    add_executable(oa-kingdoms-app-renderer-ladder-test tests/renderer_ladder_test.cpp
      src/renderer_ladder.cpp)
    target_include_directories(oa-kingdoms-app-renderer-ladder-test PRIVATE src)
    target_link_libraries(oa-kingdoms-app-renderer-ladder-test PRIVATE oa-kingdoms-present-scene
      oa-kingdoms-sim-visibility oa-kingdoms-present-core oa-present-card-scene-test-card oa-test-support oa-options)
    add_test(NAME kingdoms-app-renderer-ladder COMMAND oa-kingdoms-app-renderer-ladder-test)

    # The installed models, by the game's own layers and by the shared card
    # scene, and a pack's model as the turned view's builder draws it.
    add_executable(oa-kingdoms-app-card-models-test tests/card_models_test.cpp)
    # The battle's own header includes every module the game library links.
    target_include_directories(oa-kingdoms-app-card-models-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-app-card-models-test PRIVATE oa-kingdoms-app
      oa-kingdoms-present-model oa-kingdoms-present-scene oa-kingdoms-present-core
      oa-app-renderer-live oa-present-scene oa-present-model-binding
      oa-present-card-scene-test-card oa-test-game-data oa-test-support oa-options)
    add_test(NAME kingdoms-app-card-models COMMAND oa-kingdoms-app-card-models-test --data)
    oa_kingdoms_game_data_tests(kingdoms-app-card-models)

    # The enhanced Kingdoms models against the installed game: every piece of
    # each original and of its unit's script has its node in the pack's model,
    # and at three moments of that script the pose a match makes of the pack's
    # model has each piece as the unit's own.
    add_executable(oa-kingdoms-app-enhanced-models-test tests/enhanced_models_test.cpp)
    target_include_directories(oa-kingdoms-app-enhanced-models-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-app-enhanced-models-test PRIVATE oa-kingdoms-app
      oa-kingdoms-present-model oa-kingdoms-present-scene oa-kingdoms-present-core
      oa-kingdoms-sim-script oa-present-model-binding oa-present-materials oa-present-scene
      oa-base-text oa-formats-cob oa-formats-gltf oa-formats-zip
      oa-test-game-data oa-test-support oa-options)
    oa_add_kingdoms_game_data_test(kingdoms-enhanced-models-pieces-data
      oa-kingdoms-app-enhanced-models-test)
    oa_kingdoms_enhanced_models_tests(kingdoms-enhanced-models-pieces-data)
    set_tests_properties(kingdoms-enhanced-models-pieces-data PROPERTIES TIMEOUT 120)
  endif()

  add_executable(oa-kingdoms-app-battle-picture-test tests/battle_picture_test.cpp)
  target_include_directories(oa-kingdoms-app-battle-picture-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-battle-picture-test PRIVATE oa-kingdoms-app oa-app-automation-input
    oa-present-model-pipeline oa-kingdoms-present-scene oa-kingdoms-sim-core
    oa-kingdoms-ui-screens-campaign oa-kingdoms-ui-frontend oa-kingdoms-data-campaign oa-formats-gui
    oa-base-sha256 oa-kingdoms-data-defs-effects oa-kingdoms-present-surface oa-ui-key-bindings
    oa-formats-ota oa-formats-tnt oa-kingdoms-core-game oa-kingdoms-core-unit oa-kingdoms-platform
    oa-kingdoms-sim-scenario oa-formats-hpi oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-app-battle-picture-data COMMAND oa-kingdoms-app-battle-picture-test)
  oa_kingdoms_game_data_tests(kingdoms-app-battle-picture-data)

  add_executable(oa-kingdoms-app-cast-ring-test tests/cast_ring_test.cpp)
  target_include_directories(oa-kingdoms-app-cast-ring-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_link_libraries(oa-kingdoms-app-cast-ring-test PRIVATE oa-kingdoms-app
    oa-kingdoms-data-defs-sides oa-kingdoms-data-defs-effects oa-formats-hpi
    oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-app-cast-ring-data COMMAND oa-kingdoms-app-cast-ring-test)
  oa_kingdoms_game_data_tests(kingdoms-app-cast-ring-data)

  # Every installed model as the battle draws it: what is clear, the panels in
  # a player's colour, stone and ice.
  add_executable(oa-kingdoms-app-model-colours-test tests/model_colours_test.cpp)
  target_include_directories(oa-kingdoms-app-model-colours-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_link_libraries(oa-kingdoms-app-model-colours-test PRIVATE oa-kingdoms-app
    oa-kingdoms-data-defs-sides oa-kingdoms-present-model oa-kingdoms-present-core
    oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-app-model-colours-data COMMAND oa-kingdoms-app-model-colours-test)
  oa_kingdoms_game_data_tests(kingdoms-app-model-colours-data)

  # A test that plays the installed game from its main menu links all it opens.
  set(oa_kingdoms_menu_play_libraries oa-kingdoms-app
    oa-kingdoms-ui-frontend oa-kingdoms-ui-gui oa-kingdoms-ui-screens-campaign
    oa-kingdoms-ui-screens-loadsave oa-kingdoms-ui-screens-multiplayer
    oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-ingame-menus
    oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-movies oa-kingdoms-ui-shell
    oa-kingdoms-data-campaign oa-data-campaign-file oa-kingdoms-sim-scenario
    oa-kingdoms-sim-ai oa-kingdoms-sim-map oa-kingdoms-data-persist oa-data-save-bank
    oa-formats-gui oa-formats-hpi oa-formats-ota oa-formats-tnt oa-audio-output
    oa-app-automation-input oa-ui-key-bindings oa-ui-first-run oa-ui-settings oa-platform-display-modes
    oa-platform-shims oa-platform-preferences oa-kingdoms-present-surface oa-base-bytes
    oa-sim-trace-stream oa-test-support oa-test-game-data oa-options)
  add_executable(oa-kingdoms-app-resume-match-test tests/resume_match_test.cpp)
  add_executable(oa-kingdoms-app-battle-boxes-test tests/battle_boxes_test.cpp)
  add_executable(oa-kingdoms-app-battle-panel-test tests/battle_panel_test.cpp)
  add_executable(oa-kingdoms-app-connection-boxes-test tests/connection_boxes_test.cpp)
  add_executable(oa-kingdoms-app-chapter-small-map-test tests/chapter_small_map_test.cpp)
  add_executable(oa-kingdoms-app-menu-answers-test tests/menu_answers_test.cpp)
  add_executable(oa-kingdoms-app-help-lines-test tests/help_lines_test.cpp)
  foreach(oa_menu_play_test resume-match battle-boxes battle-panel connection-boxes menu-answers
      help-lines chapter-small-map)
    target_include_directories(oa-kingdoms-app-${oa_menu_play_test}-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-app-${oa_menu_play_test}-test PRIVATE
      ${oa_kingdoms_menu_play_libraries})
  endforeach()
  add_test(NAME kingdoms-app-battle-boxes-data COMMAND oa-kingdoms-app-battle-boxes-test)
  oa_kingdoms_game_data_tests(kingdoms-app-battle-boxes-data)
  add_test(NAME kingdoms-app-battle-panel-data COMMAND oa-kingdoms-app-battle-panel-test)
  oa_kingdoms_game_data_tests(kingdoms-app-battle-panel-data)
  # A run without a window opens its sound only on the dummy driver.
  set_property(TEST kingdoms-app-battle-panel-data APPEND PROPERTY ENVIRONMENT
    "SDL_AUDIO_DRIVER=dummy")
  add_test(NAME kingdoms-app-connection-boxes-data COMMAND oa-kingdoms-app-connection-boxes-test)
  oa_kingdoms_game_data_tests(kingdoms-app-connection-boxes-data)
  target_link_libraries(oa-kingdoms-app-chapter-small-map-test PRIVATE oa-base-sha256)
  add_test(NAME kingdoms-app-chapter-small-map-data
    COMMAND oa-kingdoms-app-chapter-small-map-test)
  oa_kingdoms_game_data_tests(kingdoms-app-chapter-small-map-data)
  # Four chapters load, one after another.
  set_tests_properties(kingdoms-app-chapter-small-map-data PROPERTIES TIMEOUT 300)
  add_test(NAME kingdoms-app-menu-answers-data COMMAND oa-kingdoms-app-menu-answers-test)
  oa_kingdoms_game_data_tests(kingdoms-app-menu-answers-data)
  target_link_libraries(oa-kingdoms-app-help-lines-test PRIVATE oa-kingdoms-ui-language)
  add_test(NAME kingdoms-app-help-lines-data COMMAND oa-kingdoms-app-help-lines-test)
  oa_kingdoms_game_data_tests(kingdoms-app-help-lines-data)
  add_test(NAME kingdoms-app-resume-match-data COMMAND oa-kingdoms-app-resume-match-test)
  oa_kingdoms_game_data_tests(kingdoms-app-resume-match-data)
  set_tests_properties(kingdoms-app-resume-match-data PROPERTIES TIMEOUT 900)

  add_executable(oa-kingdoms-app-match-shroud-test tests/match_shroud_test.cpp)
  target_include_directories(oa-kingdoms-app-match-shroud-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-shroud-test PRIVATE oa-kingdoms-app
    oa-kingdoms-sim-visibility oa-test-support oa-options)
  add_test(NAME kingdoms-app-match-shroud COMMAND oa-kingdoms-app-match-shroud-test)

  add_executable(oa-kingdoms-app-match-turned-test tests/match_turned_test.cpp)
  target_include_directories(oa-kingdoms-app-match-turned-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-turned-test PRIVATE oa-kingdoms-app
    oa-kingdoms-sim-visibility oa-kingdoms-present-effects oa-kingdoms-present-view
    oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-app-match-turned COMMAND oa-kingdoms-app-match-turned-test)

  add_executable(oa-kingdoms-app-map-features-test tests/map_features_test.cpp)
  target_include_directories(oa-kingdoms-app-map-features-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-map-features-test PRIVATE oa-kingdoms-app
    oa-kingdoms-sim-scenario oa-kingdoms-sim-features-placement oa-kingdoms-data-defs-features
    oa-formats-tnt oa-test-support oa-options)
  add_test(NAME kingdoms-app-map-features COMMAND oa-kingdoms-app-map-features-test)

  add_executable(oa-kingdoms-app-seat-picture-test tests/seat_picture_test.cpp)
  target_include_directories(oa-kingdoms-app-seat-picture-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-seat-picture-test PRIVATE oa-kingdoms-app
    oa-kingdoms-sim-economy oa-test-support oa-options)
  add_test(NAME kingdoms-app-seat-picture COMMAND oa-kingdoms-app-seat-picture-test)

  add_executable(oa-kingdoms-app-match-terrain-test tests/match_terrain_test.cpp)
  target_include_directories(oa-kingdoms-app-match-terrain-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-terrain-test PRIVATE oa-kingdoms-app
    oa-kingdoms-ui-hud oa-formats-gaf
    oa-kingdoms-sim-scenario oa-kingdoms-sim-features-placement oa-kingdoms-present-core
    oa-formats-tnt oa-kingdoms-data-defs-features oa-test-support oa-options)
  add_test(NAME kingdoms-app-match-terrain COMMAND oa-kingdoms-app-match-terrain-test)

  # The renderer host's start-up test draws a known pattern whose processor
  # picture the program links (oa-app-render-pattern); a test links it too.
  set(oa_kingdoms_app_test_pattern)
  if(OA_BUILD_PLATFORM)
    set(oa_kingdoms_app_test_pattern oa-app-shell-render-host oa-app-render-pattern)
    target_link_libraries(oa-kingdoms-app-resume-match-test PRIVATE ${oa_kingdoms_app_test_pattern})
    target_link_libraries(oa-kingdoms-app-help-lines-test PRIVATE ${oa_kingdoms_app_test_pattern})
    # check_match shares a file with the runtime's start, which reaches the
    # window, so a test that reaches the battle or its terrain links it as well.
    foreach(oa_battle_test map-side match-radar match-motion flying-repair display-clock viewed-poses undrawn-battle cast-ring model-colours mission-players owner-stream-flyer mirror-stop capture playback
        lan-room launch-rules lan-control match-display battle-picture battle-boxes battle-panel connection-boxes menu-answers chapter-small-map card-models enhanced-models match-turned)
      target_link_libraries(oa-kingdoms-app-${oa_battle_test}-test PRIVATE
        ${oa_kingdoms_app_test_pattern})
    endforeach()
    add_executable(oa-kingdoms-app-keyboard-change-test tests/keyboard_change_test.cpp)
    target_include_directories(oa-kingdoms-app-keyboard-change-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-app-keyboard-change-test PRIVATE
      ${oa_kingdoms_menu_play_libraries} ${oa_kingdoms_app_test_pattern} SDL3::SDL3)
    add_test(NAME kingdoms-app-keyboard-change-data COMMAND oa-kingdoms-app-keyboard-change-test)
    oa_kingdoms_game_data_tests(kingdoms-app-keyboard-change-data)
    set_tests_properties(kingdoms-app-keyboard-change-data PROPERTIES
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
    add_executable(oa-kingdoms-app-live-play-test tests/live_play_test.cpp)
    target_include_directories(oa-kingdoms-app-live-play-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-app-live-play-test PRIVATE
      ${oa_kingdoms_menu_play_libraries} ${oa_kingdoms_app_test_pattern} oa-app-automation-input SDL3::SDL3)
    add_test(NAME kingdoms-app-live-play-data COMMAND oa-kingdoms-app-live-play-test)
    oa_kingdoms_game_data_tests(kingdoms-app-live-play-data)
    set_tests_properties(kingdoms-app-live-play-data PROPERTIES
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
    add_executable(oa-kingdoms-app-menu-sounds-test tests/menu_sounds_test.cpp)
    target_include_directories(oa-kingdoms-app-menu-sounds-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-app-menu-sounds-test PRIVATE
      ${oa_kingdoms_menu_play_libraries} oa-kingdoms-app-multiplayer-fixture
      ${oa_kingdoms_app_test_pattern}
      oa-kingdoms-ui-screens-skirmish oa-kingdoms-audio-sound)
    add_test(NAME kingdoms-app-menu-sounds-data COMMAND oa-kingdoms-app-menu-sounds-test)
    oa_kingdoms_game_data_tests(kingdoms-app-menu-sounds-data)
    set_tests_properties(kingdoms-app-menu-sounds-data PROPERTIES
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
    # start_from_command_line pulls the shell renderer. Its pattern picture is a
    # separate archive, so the linker has to see the two together. A linker that
    # walks each archive once keeps the pair in a rescan group. A linker with no
    # such group takes every object of both archives, which resolves the same
    # references. The plain link of the host, through the game library, is
    # replaced so the two features are not mixed.
    if(CMAKE_CXX_LINK_GROUP_USING_RESCAN_SUPPORTED OR CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED)
      target_link_libraries(oa-kingdoms-app-match-mutators-test PRIVATE
        "$<LINK_GROUP:RESCAN,oa-app-shell-render-host,oa-app-render-pattern>")
    else()
      set_property(TARGET oa-kingdoms-app-match-mutators-test PROPERTY LINK_LIBRARY_OVERRIDE
        "WHOLE_ARCHIVE,oa-app-shell-render-host"
        "WHOLE_ARCHIVE,oa-app-render-pattern")
      target_link_libraries(oa-kingdoms-app-match-mutators-test PRIVATE
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,oa-app-shell-render-host,oa-app-render-pattern>")
    endif()
  endif()
  add_executable(oa-kingdoms-app-test tests/runtime_test.cpp)
  target_link_libraries(oa-kingdoms-app-test PRIVATE oa-kingdoms-app oa-ui-first-run oa-kingdoms-ui-gui oa-formats-hpi oa-test-support oa-ui-settings oa-platform-preferences
    oa-kingdoms-present-output oa-kingdoms-present-surface oa-platform-shims oa-platform-display-modes
    oa-kingdoms-ui-screens-multiplayer oa-kingdoms-session-recorder
    oa-kingdoms-session-recorder-test-relay oa-kingdoms-ui-screens-skirmish
    ${oa_kingdoms_app_test_pattern} oa-options oa-app-automation-input oa-formats-gui oa-test-game-data)
  add_test(NAME kingdoms-app COMMAND oa-kingdoms-app-test)
  add_test(NAME kingdoms-app-options-artwork COMMAND oa-kingdoms-app-test --data)
  oa_kingdoms_game_data_tests(kingdoms-app-options-artwork)
  oa_kingdoms_corpus_tests(kingdoms-app-options-artwork)
  # With the platform layer, the stand-in menu is also presented in a window
  # on SDL's dummy video driver and its software renderer, and the window
  # itself is tested: what it presents, read back from its renderer, its
  # texture filled again only when needed, its bars and its events.
  if(OA_BUILD_PLATFORM)
    target_compile_definitions(oa-kingdoms-app-test PRIVATE OA_KINGDOMS_TEST_WINDOW=1)
    target_include_directories(oa-kingdoms-app-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-app-test PRIVATE SDL3::SDL3 oa-kingdoms-ui-screens-skirmish oa-ui-key-bindings
      oa-kingdoms-ui-screens-ingame-menus oa-kingdoms-ui-screens-dialogs
      oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-loadsave oa-kingdoms-audio-sound
      oa-kingdoms-audio-music oa-kingdoms-ui-shell oa-kingdoms-platform oa-ui-engine-settings
      oa-kingdoms-ui-screens-movies oa-audio-output oa-app-shell-folder-open
      oa-app-shell-user-folder oa-ui-paint oa-ui-oa-layer)
    set_property(TEST kingdoms-app kingdoms-app-options-artwork APPEND PROPERTY
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
  endif()

  # Menu pictures, font loading and how many frames a run draws.
  add_executable(oa-kingdoms-app-controls-test tests/controls_test.cpp)
  target_include_directories(oa-kingdoms-app-controls-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-controls-test PRIVATE oa-kingdoms-app oa-formats-hpi
    oa-formats-gui oa-formats-png oa-kingdoms-core-ui oa-kingdoms-present-surface oa-test-support
    ${oa_kingdoms_app_test_pattern} oa-options)
  oa_copy_text_fonts(oa-kingdoms-app-controls-test "$<TARGET_FILE_DIR:oa-kingdoms-app-controls-test>")
  add_test(NAME kingdoms-app-controls COMMAND oa-kingdoms-app-controls-test)

  add_executable(oa-kingdoms-app-campaign-test tests/campaign_test.cpp)
  target_include_directories(oa-kingdoms-app-campaign-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-campaign-test PRIVATE oa-kingdoms-app oa-kingdoms-ui-frontend
    oa-kingdoms-ui-screens-campaign oa-kingdoms-data-campaign oa-data-campaign-file oa-kingdoms-sim-scenario oa-formats-gui oa-formats-hpi oa-kingdoms-present-surface oa-test-support
    oa-test-game-data oa-options)
  add_test(NAME kingdoms-app-campaign COMMAND oa-kingdoms-app-campaign-test)
  add_test(NAME kingdoms-app-campaign-data COMMAND oa-kingdoms-app-campaign-test --data)
  oa_kingdoms_game_data_tests(kingdoms-app-campaign-data)

  # The main menu's pointer and keys over its window records: what the
  # pointer hovers, presses and releases, the help line, the movie buttons'
  # hit boxes, Exit, the keys, and the input file's steps.
  add_library(oa-kingdoms-app-multiplayer-fixture STATIC tests/multiplayer_fixture.cpp)
  add_library(oa::kingdoms::app::multiplayer_fixture ALIAS oa-kingdoms-app-multiplayer-fixture)
  target_include_directories(oa-kingdoms-app-multiplayer-fixture PUBLIC tests/include PRIVATE src)
  target_link_libraries(oa-kingdoms-app-multiplayer-fixture PUBLIC oa-kingdoms-ui-screens-multiplayer
    PRIVATE oa-kingdoms-app oa-test-support oa-options)

  # A player who goes to a battle room by clicks and keys, for the tests of
  # both ways there.
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_library(oa-kingdoms-app-visitor-fixture STATIC tests/visitor_fixture.cpp)
    add_library(oa::kingdoms::app::visitor_fixture ALIAS oa-kingdoms-app-visitor-fixture)
    target_include_directories(oa-kingdoms-app-visitor-fixture PUBLIC tests/include PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-app-visitor-fixture PUBLIC oa-kingdoms-app-extension
      PRIVATE oa-kingdoms-app-multiplayer-fixture oa-kingdoms-app oa-kingdoms-ui-screens-multiplayer
        oa-formats-gui oa-test-game-data oa-test-support oa-options)
  endif()

  add_executable(oa-kingdoms-app-input-test tests/menu_input_test.cpp)
  target_include_directories(oa-kingdoms-app-input-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-input-test PRIVATE oa-kingdoms-app oa-kingdoms-ui-language oa-kingdoms-ui-gui oa-kingdoms-ui-screens-campaign oa-kingdoms-platform oa-kingdoms-data-campaign oa-kingdoms-sim-scenario oa-formats-tdf oa-formats-gui oa-platform-preferences
    oa-kingdoms-present-surface oa-ui-key-bindings oa-kingdoms-audio-music oa-formats-hpi oa-formats-ota oa-formats-tnt oa-kingdoms-netgame-lobby oa-kingdoms-ui-frontend oa-data-languages
    oa-kingdoms-core-game oa-kingdoms-core-net oa-kingdoms-netgame-transport
    oa-app-automation-input oa-ui-first-run oa-ui-settings oa-test-support ${oa_kingdoms_app_test_pattern} oa-options)
  add_test(NAME kingdoms-app-input COMMAND oa-kingdoms-app-input-test)

  add_executable(oa-kingdoms-app-dialogs-test tests/dialogs_test.cpp)
  target_include_directories(oa-kingdoms-app-dialogs-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_link_libraries(oa-kingdoms-app-dialogs-test PRIVATE oa-kingdoms-app oa-kingdoms-app-multiplayer-fixture
    oa-kingdoms-platform oa-kingdoms-ui-screens-loadsave oa-platform-display-modes
    oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-screens-options
    oa-kingdoms-ui-screens-ingame-menus
    oa-kingdoms-ui-screens-dialogs oa-app-automation-input oa-formats-gui oa-formats-hpi
    oa-kingdoms-ui-screens-movies oa-audio-output oa-ui-key-bindings oa-ui-first-run oa-ui-settings
    oa-kingdoms-ui-shell oa-platform-shims oa-platform-preferences oa-base-bytes oa-data-languages
    oa-test-game-data oa-test-support ${oa_kingdoms_app_test_pattern} oa-options)
  add_test(NAME kingdoms-app-dialogs-data COMMAND oa-kingdoms-app-dialogs-test)
  oa_kingdoms_game_data_tests(kingdoms-app-dialogs-data)
  target_compile_definitions(oa-kingdoms-app-dialogs-test PRIVATE
    "OA_INTERFACE_WORDS=\"${PROJECT_SOURCE_DIR}/languages/interface.tdf\"")
  # A host's room and the lists of maps with a map pack's map that cannot be played.
  add_test(NAME kingdoms-app-map-pack-rooms-data COMMAND oa-kingdoms-app-dialogs-test map-packs)
  oa_kingdoms_game_data_tests(kingdoms-app-map-pack-rooms-data)
  set_tests_properties(kingdoms-app-dialogs-data PROPERTIES TIMEOUT 180)

  add_executable(oa-kingdoms-app-finish-test tests/finish_test.cpp)
  target_include_directories(oa-kingdoms-app-finish-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-finish-test PRIVATE oa-kingdoms-app oa-kingdoms-ui-gui
    oa-kingdoms-ui-screens-endgame oa-kingdoms-netgame-match-status oa-kingdoms-ui-screens-loadsave
    oa-kingdoms-ui-screens-loadsave-test-bank oa-platform-display-modes
    oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-screens-options
    oa-kingdoms-ui-screens-ingame-menus oa-kingdoms-ui-screens-dialogs
    oa-kingdoms-ui-screens-movies oa-kingdoms-sim-scenario oa-formats-ota oa-formats-tnt oa-formats-hpi
    oa-formats-gui oa-audio-output oa-app-automation-input oa-ui-key-bindings oa-ui-first-run oa-ui-settings oa-kingdoms-ui-shell
    oa-platform-shims oa-platform-preferences oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  add_test(NAME kingdoms-app-finish COMMAND oa-kingdoms-app-finish-test)
  add_test(NAME kingdoms-app-finish-data COMMAND oa-kingdoms-app-finish-test --data)
  oa_kingdoms_game_data_tests(kingdoms-app-finish-data)
  set_tests_properties(kingdoms-app-finish-data PROPERTIES TIMEOUT 180)

  # Open Annihilation's own screens over a run of Kingdoms. They need the OA
  # layer, which the platform layer brings, and the interface's typefaces.
  if(OA_BUILD_PLATFORM)
    target_compile_definitions(oa-kingdoms-app-finish-test PRIVATE OA_KINGDOMS_TEST_WINDOW=1)
    target_link_libraries(oa-kingdoms-app-finish-test PRIVATE oa-ui-oa-layer)
    add_executable(oa-kingdoms-app-oa-screens-test tests/oa_screens_test.cpp)
    target_include_directories(oa-kingdoms-app-oa-screens-test PRIVATE src)
    target_link_libraries(oa-kingdoms-app-oa-screens-test PRIVATE oa-kingdoms-app oa-ui-oa-layer oa-ui-first-run
      oa-app-content oa-app-package-install-held-files oa-formats-zip oa-netgame-http-fixture
      oa-ui-settings oa-ui-game-switch oa-ui-library oa-ui-kit oa-ui-engine-settings
      oa-app-automation-input oa-app-shell-user-folder oa-kingdoms-ui-language oa-kingdoms-platform
      oa-platform-preferences oa-data-languages oa-formats-gui oa-kingdoms-ui-screens-multiplayer
      oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-ingame-menus
      oa-kingdoms-ui-screens-loadsave oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-movies
      oa-kingdoms-ui-shell oa-kingdoms-audio-sound oa-kingdoms-audio-music oa-audio-output
      oa-ui-key-bindings oa-ui-key-editor oa-platform-shims oa-test-support ${oa_kingdoms_app_test_pattern} oa-options)
    oa_copy_text_fonts(oa-kingdoms-app-oa-screens-test
      "$<TARGET_FILE_DIR:oa-kingdoms-app-oa-screens-test>")
    add_test(NAME kingdoms-app-oa-screens COMMAND oa-kingdoms-app-oa-screens-test)

    add_executable(oa-kingdoms-app-classic-fonts-test tests/classic_fonts_test.cpp)
    target_include_directories(oa-kingdoms-app-classic-fonts-test PRIVATE src)
    target_link_libraries(oa-kingdoms-app-classic-fonts-test PRIVATE oa-kingdoms-app
      oa-ui-oa-layer oa-ui-kit oa-formats-hpi oa-present oa-test-game-data oa-test-support oa-options)
    oa_copy_text_fonts(oa-kingdoms-app-classic-fonts-test "$<TARGET_FILE_DIR:oa-kingdoms-app-classic-fonts-test>")
    add_test(NAME kingdoms-app-classic-fonts-data COMMAND oa-kingdoms-app-classic-fonts-test
      "${CMAKE_SOURCE_DIR}/languages/interface.tdf")
    oa_kingdoms_game_data_tests(kingdoms-app-classic-fonts-data)

    add_executable(oa-kingdoms-app-message-boxes-test tests/message_boxes_test.cpp)
    target_include_directories(oa-kingdoms-app-message-boxes-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-app-message-boxes-test PRIVATE
      ${oa_kingdoms_menu_play_libraries} oa-kingdoms-app-multiplayer-fixture
      oa-kingdoms-data-languages oa-kingdoms-ui-language oa-data-languages oa-ui-oa-layer
      oa-ui-kit oa-ui-engine-settings oa-ui-game-switch oa-ui-library oa-platform-game-installs
      ${oa_kingdoms_app_test_pattern})
    oa_copy_text_fonts(oa-kingdoms-app-message-boxes-test
      "$<TARGET_FILE_DIR:oa-kingdoms-app-message-boxes-test>")
    add_test(NAME kingdoms-app-message-boxes-data COMMAND oa-kingdoms-app-message-boxes-test
      "${CMAKE_SOURCE_DIR}/languages/interface.tdf")
    oa_kingdoms_game_data_tests(kingdoms-app-message-boxes-data)
    set_tests_properties(kingdoms-app-message-boxes-data PROPERTIES TIMEOUT 300)
  endif()

  # The extension table's test. It is added here, with the app, because the
  # table is part of this target.
  add_executable(oa-kingdoms-app-extension-test tests/extension_table_test.cpp)
  target_link_libraries(oa-kingdoms-app-extension-test PRIVATE oa-kingdoms-app oa-test-support oa-platform-shims
    oa-options)
  add_test(NAME kingdoms-app-extension COMMAND oa-kingdoms-app-extension-test)

  # The War Room entry pressed in the running game, with an extension of the
  # test's own in the list the build generates.
  add_executable(oa-kingdoms-app-war-room-test tests/war_room_entry_test.cpp)
  target_link_libraries(oa-kingdoms-app-war-room-test PRIVATE oa-kingdoms-app
    oa-test-support oa-test-game-data oa-platform-shims ${oa_kingdoms_app_test_pattern} oa-options)
  add_test(NAME kingdoms-app-war-room-entry-data COMMAND oa-kingdoms-app-war-room-test)
  oa_kingdoms_game_data_tests(kingdoms-app-war-room-entry-data)
  set_tests_properties(kingdoms-app-war-room-entry-data PROPERTIES TIMEOUT 180)
  set_property(TEST kingdoms-app-war-room-entry-data APPEND PROPERTY ENVIRONMENT
    "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")

  add_executable(oa-kingdoms-app-data-test tests/install_test.cpp)
  target_include_directories(oa-kingdoms-app-data-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_link_libraries(oa-kingdoms-app-data-test PRIVATE oa-kingdoms-app oa-ui-first-run oa-kingdoms-ui-gui oa-formats-hpi
    oa-kingdoms-ui-screens-skirmish oa-formats-ota oa-formats-tnt
    oa-kingdoms-ui-screens-options
    oa-kingdoms-ui-screens-campaign oa-kingdoms-data-campaign oa-kingdoms-sim-scenario oa-base-sha256 oa-kingdoms-platform
    oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  target_link_libraries(oa-kingdoms-app-data-test PRIVATE oa-kingdoms-ui-screens-movies
    oa-kingdoms-ui-screens-multiplayer
    oa-kingdoms-ui-screens-ingame-menus
    oa-kingdoms-ui-screens-loadsave
    oa-formats-gui oa-audio-output oa-kingdoms-audio-music oa-app-automation-input oa-ui-key-bindings
    oa-ui-first-run oa-ui-settings oa-kingdoms-ui-shell oa-kingdoms-ui-screens-dialogs
    oa-platform-shims oa-platform-preferences oa-base-bytes oa-kingdoms-data-languages)
  add_test(NAME kingdoms-app-data COMMAND oa-kingdoms-app-data-test)
  oa_kingdoms_game_data_tests(kingdoms-app-data)
  set_tests_properties(kingdoms-app-data PROPERTIES TIMEOUT 180)
  add_test(NAME kingdoms-app-name-box-data COMMAND oa-kingdoms-app-data-test --name-box)
  oa_kingdoms_game_data_tests(kingdoms-app-name-box-data)
  set_tests_properties(kingdoms-app-name-box-data PROPERTIES TIMEOUT 180)

  # The campaigns' films before and after their chapters, each part on its own.
  add_executable(oa-kingdoms-app-campaign-films-test tests/campaign_films_test.cpp)
  target_include_directories(oa-kingdoms-app-campaign-films-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-campaign-films-test PRIVATE oa-kingdoms-app
    oa-kingdoms-data-campaign oa-kingdoms-data-languages oa-kingdoms-sim-scenario
    oa-formats-bink oa-formats-gui oa-formats-hpi oa-formats-tdf
    oa-ui-first-run oa-ui-settings oa-ui-key-bindings oa-app-automation-input oa-audio-output
    oa-kingdoms-audio-music oa-kingdoms-platform oa-kingdoms-ui-gui oa-kingdoms-ui-shell
    oa-kingdoms-ui-screens-campaign oa-kingdoms-ui-screens-dialogs
    oa-kingdoms-ui-screens-ingame-menus oa-kingdoms-ui-screens-loadsave
    oa-kingdoms-ui-screens-movies oa-kingdoms-ui-screens-multiplayer
    oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-skirmish oa-platform-preferences
    oa-platform-shims oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  foreach(part victory skipped missing book saved alternate)
    add_test(NAME kingdoms-app-campaign-films-${part}-data
      COMMAND oa-kingdoms-app-campaign-films-test ${part})
    oa_kingdoms_game_data_tests(kingdoms-app-campaign-films-${part}-data)
    set_tests_properties(kingdoms-app-campaign-films-${part}-data PROPERTIES TIMEOUT 300)
    set_property(TEST kingdoms-app-campaign-films-${part}-data APPEND PROPERTY ENVIRONMENT
      "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")
  endforeach()

  # Walks representative chapters of both books through the application.
  # Separate from the adventure data test so a menu snapshot does not also
  # end a chapter.
  add_executable(oa-kingdoms-app-campaign-flow-test tests/campaign_flow_test.cpp)
  target_link_libraries(oa-kingdoms-app-campaign-flow-test PRIVATE oa-kingdoms-app
    oa-kingdoms-data-campaign oa-kingdoms-data-defs-sides oa-formats-hpi oa-formats-tdf
    oa-kingdoms-platform oa-platform-preferences oa-platform-shims oa-test-support
    oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  add_test(NAME kingdoms-app-campaign-flow COMMAND oa-kingdoms-app-campaign-flow-test)
  oa_kingdoms_game_data_tests(kingdoms-app-campaign-flow)
  # Each chapter loads its mission, so both books take longer than a menu pass.
  set_tests_properties(kingdoms-app-campaign-flow PROPERTIES TIMEOUT 900)
  set_property(TEST kingdoms-app-campaign-flow APPEND PROPERTY ENVIRONMENT
    "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")
  if(OA_BUILD_PLATFORM)
    add_executable(oa-kingdoms-app-sound-test tests/game_sound_test.cpp)
    target_include_directories(oa-kingdoms-app-sound-test PRIVATE src)
    target_link_libraries(oa-kingdoms-app-sound-test PRIVATE oa-kingdoms-app oa-kingdoms-ui-gui oa-audio-sdl ${oa_kingdoms_app_test_pattern}
      oa-ui-oa-layer oa-ui-kit
      oa-kingdoms-ui-screens-skirmish
      oa-kingdoms-ui-screens-dialogs
      oa-kingdoms-ui-screens-multiplayer
      oa-kingdoms-ui-screens-options oa-platform-display-modes
      oa-kingdoms-audio-sound oa-kingdoms-audio-music oa-kingdoms-platform oa-platform-preferences
      oa-kingdoms-ui-screens-ingame-menus
      oa-kingdoms-ui-screens-loadsave
      oa-kingdoms-ui-screens-movies oa-formats-gui oa-app-automation-input oa-ui-key-bindings
      oa-ui-first-run oa-ui-settings oa-ui-engine-settings oa-kingdoms-ui-shell oa-platform-shims oa-test-support oa-test-game-data oa-options)
    # Use the game's typefaces for the settings dialog and its slider hit areas.
    oa_copy_text_fonts(oa-kingdoms-app-finish-test "$<TARGET_FILE_DIR:oa-kingdoms-app-finish-test>")
    oa_copy_text_fonts(oa-kingdoms-app-sound-test "$<TARGET_FILE_DIR:oa-kingdoms-app-sound-test>")
    add_test(NAME kingdoms-app-sound-data COMMAND oa-kingdoms-app-sound-test)
    oa_kingdoms_game_data_tests(kingdoms-app-sound-data)
    set_property(TEST kingdoms-app-sound-data APPEND PROPERTY ENVIRONMENT
      "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy")
    target_link_libraries(oa-kingdoms-app-data-test PRIVATE SDL3::SDL3)
    target_compile_definitions(oa-kingdoms-app-data-test PRIVATE OA_KINGDOMS_TEST_WINDOW=1)
    set_property(TEST kingdoms-app-data APPEND PROPERTY ENVIRONMENT
      "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")
  endif()

  add_executable(oa-kingdoms-app-loadsave-test tests/loadsave_test.cpp)
  target_include_directories(oa-kingdoms-app-loadsave-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-loadsave-test PRIVATE oa-kingdoms-app
    oa-kingdoms-ui-screens-loadsave oa-kingdoms-ui-screens-loadsave-test-bank
    oa-kingdoms-present-surface oa-app-automation-input ${oa_kingdoms_app_test_pattern}
    oa-test-support oa-test-game-data oa-options oa-ui-first-run oa-ui-settings)
  add_test(NAME kingdoms-app-loadsave COMMAND oa-kingdoms-app-loadsave-test)
  if(OA_BUILD_PLATFORM)
    target_compile_definitions(oa-kingdoms-app-loadsave-test PRIVATE OA_KINGDOMS_TEST_WINDOW=1)
    target_link_libraries(oa-kingdoms-app-loadsave-test PRIVATE SDL3::SDL3 oa-platform-display-modes)
    set_tests_properties(kingdoms-app-loadsave PROPERTIES
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
  endif()
  oa_kingdoms_game_data_tests(kingdoms-app-loadsave)

  # Either the installed bundle itself or the unpacked demo distribution.
  set(oa_kingdoms_demo "$ENV{OA_KINGDOMS_DEMO_DIR}")
  if(EXISTS "${oa_kingdoms_demo}/files/TA_Kingdoms_Demo/demo.hpi")
    string(APPEND oa_kingdoms_demo "/files/TA_Kingdoms_Demo")
  endif()
  add_executable(oa-kingdoms-app-demo-test tests/demo_test.cpp)
  target_include_directories(oa-kingdoms-app-demo-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-demo-test PRIVATE oa-kingdoms-app oa-kingdoms-ui-gui oa-formats-hpi
    oa-formats-gui oa-platform-preferences oa-test-support oa-test-game-data
    ${oa_kingdoms_app_test_pattern} oa-options)
  add_test(NAME kingdoms-app-demo COMMAND oa-kingdoms-app-demo-test)

  add_executable(oa-kingdoms-app-language-test tests/language_menu_test.cpp)
  target_include_directories(oa-kingdoms-app-language-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-language-test PRIVATE oa-kingdoms-app oa-kingdoms-ui-language
    oa-kingdoms-ui-hud oa-kingdoms-ui-screens-movies
    oa-kingdoms-data-languages oa-formats-gui oa-formats-hpi oa-formats-tdf oa-formats-fnt
    oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-campaign oa-kingdoms-platform
    oa-kingdoms-ui-screens-endgame oa-kingdoms-ui-screens-loadsave oa-kingdoms-ui-screens-multiplayer
    oa-kingdoms-netgame-lobby oa-kingdoms-netgame-match-status oa-kingdoms-sim-core oa-kingdoms-sim-scenario oa-app-automation-input
    oa-platform-preferences oa-data-languages
    oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-app-language-data oa-kingdoms-app-language-test)

  # A Kingdoms pack replaces one string and the speech line. A Total
  # Annihilation pack gives its interface texts alone, or is not offered.
  add_executable(oa-kingdoms-app-language-packs-test tests/language_packs_test.cpp)
  target_include_directories(oa-kingdoms-app-language-packs-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-language-packs-test PRIVATE oa-kingdoms-app
    oa-kingdoms-ui-language oa-kingdoms-ui-hud oa-kingdoms-ui-screens-movies
    oa-kingdoms-data-languages oa-formats-gui oa-formats-hpi oa-formats-tdf oa-formats-fnt
    oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-campaign oa-kingdoms-platform
    oa-kingdoms-data-campaign oa-data-campaign-file oa-kingdoms-sim-scenario
    oa-kingdoms-present-surface
    oa-platform-preferences oa-data-languages
    oa-app-automation-input oa-audio-output oa-ui-key-bindings oa-ui-first-run oa-ui-settings oa-ui-kit
    oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-screens-loadsave
    oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-ingame-menus
    oa-kingdoms-ui-shell
    oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  add_test(NAME kingdoms-app-language-packs COMMAND oa-kingdoms-app-language-packs-test)
  # The campaign briefing case reads the installation. The mutation copies
  # configure from this cache and do not otherwise put the folder in the
  # environment, so the case would pass without ever reading the book.
  if(OA_KINGDOMS_GAME_DIR)
    set_property(TEST kingdoms-app-language-packs APPEND PROPERTY
      ENVIRONMENT "OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
  endif()

  # A change of another setting keeps a language nobody chose, and a language
  # chosen shows at once, through the apply step every game shares.
  if(OA_BUILD_PLATFORM)
    add_executable(oa-kingdoms-app-language-change-test tests/language_change_test.cpp)
    target_include_directories(oa-kingdoms-app-language-change-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-app-language-change-test PRIVATE oa-kingdoms-app oa-ui-first-run
      oa-app-shell-settings-sink oa-kingdoms-ui-language oa-kingdoms-platform
      oa-platform-preferences oa-ui-engine-settings oa-ui-game-switch oa-ui-settings
      ${oa_kingdoms_app_test_pattern} oa-test-support oa-options)
    add_test(NAME kingdoms-app-language-change COMMAND oa-kingdoms-app-language-change-test)

    # The OA layer's mutator and brain pickers over the installed room of Play
    # the Machine: where each room's buttons stand, and what a choice made
    # with pointer input leaves for the next match.
    add_executable(oa-kingdoms-app-setup-pickers-test tests/setup_pickers_test.cpp)
    target_include_directories(oa-kingdoms-app-setup-pickers-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-app-setup-pickers-test PRIVATE oa-kingdoms-app oa-ui-first-run
      oa-kingdoms-data-mods oa-ui-oa-layer oa-ui-brain-picker oa-ui-mutator-picker
      oa-ui-pad-controls SDL3::SDL3
      ${oa_kingdoms_app_test_pattern} oa-test-support oa-test-game-data oa-options)
    target_compile_definitions(oa-kingdoms-app-setup-pickers-test PRIVATE
      "OA_INTERFACE_WORDS=\"${PROJECT_SOURCE_DIR}/languages/interface.tdf\"")
    oa_copy_text_fonts(oa-kingdoms-app-setup-pickers-test
      "$<TARGET_FILE_DIR:oa-kingdoms-app-setup-pickers-test>")
    add_test(NAME kingdoms-app-setup-pickers-data COMMAND oa-kingdoms-app-setup-pickers-test)
    oa_kingdoms_game_data_tests(kingdoms-app-setup-pickers-data)
    set_tests_properties(kingdoms-app-setup-pickers-data PROPERTIES TIMEOUT 120)
    set_property(TEST kingdoms-app-setup-pickers-data APPEND PROPERTY ENVIRONMENT
      "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")
  endif()

  oa_add_kingdoms_game_data_test(kingdoms-app-demo-data oa-kingdoms-app-demo-test --data)
  set_tests_properties(kingdoms-app-demo-data PROPERTIES TIMEOUT 120
    ENVIRONMENT "OA_KINGDOMS_DEMO_DIR=${oa_kingdoms_demo}")

  # The game itself, each run held to its exit status, its whole standard
  # output and its whole standard error (tests/check_native_start.py), with
  # a HOME of its own. The plain start opens a window on SDL's dummy video
  # driver and its software renderer, presents the main menu, its background
  # and its controls as they rest, for three frames, and writes the last as
  # the renderer drew it. A start
  # with --headless-check and --game-dir, without OA_KINGDOMS_GAME_DIR, opens
  # no window and writes its frame: the same picture. The picture's SHA-256
  # and size are pinned, so a start that draws something else, or nothing,
  # fails. A match without a map is refused with status 2 before anything
  # is read and writes no trace.
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    foreach(order crossing formation outpost scenery alternate escape ambush fleet special death-squads
            jungle-towers roiling-oceans alliance city-gate unseen-hands)
      oa_add_kingdoms_game_data_test(kingdoms-app-campaign-${order}-data
        ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_campaign_orders.py"
        $<TARGET_FILE:oa-kingdoms-app-data-test> ${order})
      set_tests_properties(kingdoms-app-campaign-${order}-data PROPERTIES TIMEOUT 180)
    endforeach()
    # Thirty minutes of play take longer than the other chapters.
    set_tests_properties(kingdoms-app-campaign-roiling-oceans-data PROPERTIES TIMEOUT 600)
  endif()
  if(TARGET oa-game AND Python3_Interpreter_FOUND)
    set(oa_kingdoms_checks "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
    if(EXISTS "${oa_kingdoms_demo}/demo.hpi")
      # Building the demo checks also builds the program the native check starts.
      add_dependencies(oa-kingdoms-app-demo-test oa-game)
      add_test(NAME native-kingdoms-demo COMMAND ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_demo.py"
        $<TARGET_FILE:oa-game> --game kingdoms --game-dir "${oa_kingdoms_demo}"
        --headless-check --skip-intro --mute)
      set_tests_properties(native-kingdoms-demo PROPERTIES TIMEOUT 120)
    endif()
    set(oa_kingdoms_menu
      "Total Annihilation: Kingdoms\n"
      "Archives mounted: 16\n"
      "main menu\n"
      "MainMenu\n"
      "Version\n"
      "PlayComputer\n"
      "PlayStory\n"
      "Options\n"
      "PlayPlayer\n"
      "HelpText\n"
      "Exit\n"
      "Credits\n"
      "Background: anims/TitleScreen.jpg, 640x480\n"
      "Control Version: static at 174,408, 295x14, state 1 of 2, no picture, font times new "
      "roman (100b).gaf, text \"v4.0BB\": its text is drawn.\n"
      "Control PlayComputer: button at 40,192, 149x188, state 2 of 3, picture singlemachine.gaf "
      "SingleMachine0 frame 2: the main menu makes it a movie button, which draws nothing at "
      "rest.\n"
      "Control PlayStory: button at 242,202, 148x192, state 2 of 3, picture bodgirl.gaf BODGirl0 "
      "frame 2: the main menu makes it a movie button, which draws nothing at rest.\n"
      "Control Options: button at 524,406, 58x56, state 2 of 3, picture MainScreen.gaf "
      "OptionsButton frame 2: its picture is drawn.\n"
      "Control PlayPlayer: button at 419,136, 161x243, state 2 of 3, picture multiknight.gaf "
      "MultiKnight0 frame 2: the main menu makes it a movie button, which draws nothing at "
      "rest.\n"
      "Control HelpText: static at 172,441, 296x31, state 1 of 2, no picture, font times new "
      "roman (100b).gaf, no text: nothing is drawn.\n"
      "Control Exit: button at 68,407, 39x51, state 2 of 3, picture MainScreen.gaf ExitButton "
      "frame 2: its picture is drawn.\n"
      "Control Credits: button at 67,20, 143x156, state 2 of 3, no picture: the main menu makes "
      "it a movie button, which draws nothing at rest.\n"
      "OA button oa.library Library / Games 520,12 48x48\n"
      "OA button oa.settings Open Annihilation settings 580,12 48x48\n"
      "The intro is not played.\n"
      "The main menu shows its background picture, its controls and the pointer. Options and "
      "Exit show themselves pressed while held, the help line names the control under the "
      "pointer, and Exit ends the game. Play the Machine opens skirmish setup. "
      "Credits plays over the menu.\n")
    set(oa_kingdoms_last
      "The main menu is ready.\n")
    file(WRITE "${oa_kingdoms_checks}/main-menu.txt" ${oa_kingdoms_menu}
      "The frame is presented in the window.\n" ${oa_kingdoms_last})
    file(WRITE "${oa_kingdoms_checks}/main-menu-headless.txt" ${oa_kingdoms_menu}
      "The frame is not presented: this run has no window.\n" ${oa_kingdoms_last})
    set(oa_match_usage
      "--match-ticks needs --headless-check with either --terrain and one frame or menu --input-events.")
    file(WRITE "${oa_kingdoms_checks}/refused-match.txt" "${oa_match_usage}\n")
    # The main menu as the window shows it: the installation's background
    # picture, Options, Exit, Library, Settings, the version text and the
    # cursor with the pointer at 0,0, where it rests until it moves, in the
    # frame's colours, 640x480, written as a binary PPM.
    set(oa_kingdoms_menu_picture
      --size 640x480 --sha256 1dff7e0a37ee302e605ee7ccb3f94c3affde9040caba814f060f0c4e2e632b72)
    set(oa_kingdoms_start_check ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_start.py")
    set(oa_kingdoms_window --set SDL_VIDEO_DRIVER=dummy --set SDL_AUDIO_DRIVER=dummy
      --set SDL_RENDER_DRIVER=software)
    oa_add_kingdoms_native_check(native-kingdoms-main-menu ${oa_kingdoms_start_check} --status 0
      --stdout "${oa_kingdoms_checks}/main-menu.txt" --home "${oa_kingdoms_checks}/main-menu-home"
      ${oa_kingdoms_window}
      --picture "${oa_kingdoms_checks}/main-menu.ppm" ${oa_kingdoms_menu_picture}
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --frames 3
      --snapshot "${oa_kingdoms_checks}/main-menu.ppm")
    oa_add_kingdoms_native_check(native-kingdoms-main-menu-folder ${oa_kingdoms_start_check}
      --status 0 --stdout "${oa_kingdoms_checks}/main-menu-headless.txt"
      --home "${oa_kingdoms_checks}/main-menu-folder-home" --unset OA_KINGDOMS_GAME_DIR
      --picture "${oa_kingdoms_checks}/main-menu-headless.ppm" ${oa_kingdoms_menu_picture}
      -- $<TARGET_FILE:oa-game> --game kingdoms --game-dir "${OA_KINGDOMS_GAME_DIR}" --skip-intro
      --mute --headless-check --snapshot "${oa_kingdoms_checks}/main-menu-headless.ppm")
    oa_add_kingdoms_native_check(native-kingdoms-refuses-match ${oa_kingdoms_start_check} --status 2
      --stderr "${oa_kingdoms_checks}/refused-match.txt"
      --absent "${oa_kingdoms_checks}/refused-match.trace"
      --home "${oa_kingdoms_checks}/refused-match-home"
      ${oa_kingdoms_window}
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
      --match-ticks 300 --seed 7
      --trace-digest "${oa_kingdoms_checks}/refused-match.trace")
    set(oa_kingdoms_menu_checks native-kingdoms-main-menu native-kingdoms-main-menu-folder
      native-kingdoms-refuses-match)
    oa_add_kingdoms_native_check(native-kingdoms-library ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_library.py"
      --home "${oa_kingdoms_checks}/library-home"
      ${oa_kingdoms_window}
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --frames 8)
    if(TEST native-kingdoms-library)
      set_tests_properties(native-kingdoms-library PROPERTIES TIMEOUT 180)
    endif()
    # The Active tab's expansions, with The Iron Plague and without its archives.
    oa_add_kingdoms_native_check(native-kingdoms-library-expansions ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_library_expansions.py"
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    if(TEST native-kingdoms-library-expansions)
      set_tests_properties(native-kingdoms-library-expansions PROPERTIES TIMEOUT 300)
    endif()
    # The same Library while its mod is played: what is made for that mod fits.
    oa_add_kingdoms_native_check(native-kingdoms-library-played ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_library.py" --played
      --home "${oa_kingdoms_checks}/library-played-home"
      ${oa_kingdoms_window}
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --frames 8)
    if(TEST native-kingdoms-library-played)
      set_tests_properties(native-kingdoms-library-played PROPERTIES TIMEOUT 180)
    endif()
    # Settings and the Library over the main menu and a battle, in three
    # windows, at the windows' own pixels and the player's interface size.
    oa_add_kingdoms_native_check(native-kingdoms-overlay ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_overlay.py"
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    if(TEST native-kingdoms-overlay)
      set_tests_properties(native-kingdoms-overlay PROPERTIES TIMEOUT 300 PROCESSORS 3)
    endif()
    # The menus, their boxes, OA's dialogs and a battle in windows smaller than
    # the menus' own canvas: drawn whole, and pressed where they are drawn.
    oa_add_kingdoms_native_check(native-kingdoms-small-window ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_small_window.py"
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    if(TEST native-kingdoms-small-window)
      set_tests_properties(native-kingdoms-small-window PROPERTIES TIMEOUT 300 PROCESSORS 4)
    endif()
    # The welcome over the main menu, in four windows: its three steps, the
    # OA buttons in their spotlight, the menu after it and the next start, and
    # a language pack a registry on this machine serves.
    set(oa_kingdoms_tour_tool)
    if(TARGET oa-tool)
      set(oa_kingdoms_tour_tool --tool $<TARGET_FILE:oa-tool>)
    endif()
    oa_add_kingdoms_native_check(native-kingdoms-tour ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_tour.py" ${oa_kingdoms_tour_tool}
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    if(TEST native-kingdoms-tour)
      set_tests_properties(native-kingdoms-tour PROPERTIES TIMEOUT 300 PROCESSORS 4)
    endif()
    # The screen size and the renderer a player chooses, in the battle they
    # give, and with both games installed the window's size and place from
    # one game to the other and back.
    set(oa_kingdoms_both)
    if(IS_DIRECTORY "${OA_GAME_DIR}")
      set(oa_kingdoms_both --game-dir "${OA_GAME_DIR}")
    endif()
    oa_add_kingdoms_native_check(native-kingdoms-display ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_display.py" ${oa_kingdoms_both}
      $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-display)
      set_tests_properties(native-kingdoms-display PROPERTIES TIMEOUT 300 PROCESSORS 3)
    endif()
    # The setup's copy from a changed place, cancelled and killed, and a start
    # on a damaged copy, at two window sizes.
    oa_add_kingdoms_native_check(native-kingdoms-changed-files ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_changed_files.py" $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-changed-files)
      set_tests_properties(native-kingdoms-changed-files PROPERTIES TIMEOUT 300 PROCESSORS 4)
    endif()
    # A switch for each installed graphics pack, worked in Settings over a
    # battle in each renderer: no heading without a pack for Kingdoms, 0
    # stored for a pack turned off, kept by the next start. The battle has a
    # lodestone the pack gives a model of, which goes and comes as OK closes
    # Settings.
    oa_add_kingdoms_native_check(native-kingdoms-graphics-packs ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_settings.py"
      $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-graphics-packs)
      set_tests_properties(native-kingdoms-graphics-packs PROPERTIES TIMEOUT 300 PROCESSORS 3)
    endif()
    # Choices after a failed start and an interruption, including loading a saved battle.
    if(TARGET oa-tool)
      foreach(size IN ITEMS 640x480 1920x1080)
        oa_add_kingdoms_native_check(native-kingdoms-start-questions-${size} ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_start_questions.py"
          $<TARGET_FILE:oa-game> $<TARGET_FILE:oa-tool> ${size})
        if(TEST native-kingdoms-start-questions-${size})
          set_tests_properties(native-kingdoms-start-questions-${size} PROPERTIES TIMEOUT 600)
        endif()
      endforeach()
    endif()
    # A graphics pack from a registry on this machine: found, installed by GET,
    # turned off, updated and still off, and removed, by input events. Then a
    # mutator and a brain from it are chosen in a battle room and played.
    if(TARGET oa-tool)
      oa_add_kingdoms_native_check(native-kingdoms-map-packs ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_map_packs.py"
        $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>)
      if(TEST native-kingdoms-map-packs)
        set_tests_properties(native-kingdoms-map-packs PROPERTIES TIMEOUT 600 PROCESSORS 2)
        oa_kingdoms_hosting_checks(native-kingdoms-map-packs)
      endif()
      oa_add_kingdoms_native_check(native-kingdoms-room-missing ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_room_missing.py"
        $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>)
      if(TEST native-kingdoms-room-missing)
        set_tests_properties(native-kingdoms-room-missing PROPERTIES TIMEOUT 360 PROCESSORS 2)
        oa_kingdoms_hosting_checks(native-kingdoms-room-missing)
      endif()
      oa_add_kingdoms_native_check(native-kingdoms-library-registry ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_library_registry.py"
        --tool $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>)
      if(TEST native-kingdoms-library-registry)
        set_tests_properties(native-kingdoms-library-registry PROPERTIES TIMEOUT 600 PROCESSORS 4)
      endif()
    endif()
    # One player shares a recording, the other downloads it and watches the battle.
    oa_add_kingdoms_native_check(native-kingdoms-replays-core-prime ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_shared_recordings.py"
      $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-replays-core-prime)
      set_tests_properties(native-kingdoms-replays-core-prime PROPERTIES TIMEOUT 300)
    endif()
    # A battle's recording shared as unlisted by one account and fetched by another,
    # with a stand-in for Core Prime. The same steps run on the live service when
    # OA_REPLAY_LIVE asks for them, and skip otherwise.
    set(live_recording "${CMAKE_CURRENT_SOURCE_DIR}/tests/live/check_native_recording_round_trip.py")
    oa_add_kingdoms_native_check(native-kingdoms-replays-round-trip ${Python3_EXECUTABLE}
      "${live_recording}" --rehearse --game $<TARGET_FILE:oa-game>
      --work "${oa_kingdoms_checks}/replays-round-trip")
    oa_add_kingdoms_native_check(native-kingdoms-replays-live ${Python3_EXECUTABLE}
      "${live_recording}" --game $<TARGET_FILE:oa-game>
      --work "${oa_kingdoms_checks}/replays-live")
    if(TEST native-kingdoms-replays-live)
      set_tests_properties(native-kingdoms-replays-round-trip PROPERTIES TIMEOUT 300)
      set_tests_properties(native-kingdoms-replays-live PROPERTIES TIMEOUT 4500 SKIP_RETURN_CODE 77
        RESOURCE_LOCK kingdoms-live-accounts)
      oa_kingdoms_hosting_checks(native-kingdoms-replays-round-trip native-kingdoms-replays-live)
    endif()
    # Updates in Settings, with a signed feed served on this machine: the
    # release found by itself, and Never, which says so and asks for nothing.
    oa_add_kingdoms_native_check(native-kingdoms-updates ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_updates.py"
      --self-update $<BOOL:${OA_SELF_UPDATE}> $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-updates)
      set_tests_properties(native-kingdoms-updates PROPERTIES TIMEOUT 240)
    endif()
    # The report of a check, to a server on this machine: Kingdoms' own, one
    # the server refuses, none at Never, and with both games installed the
    # game each report names after a switch without leaving the program.
    if(TARGET oa-tool)
      set(report_check "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_update_report.py")
      oa_add_kingdoms_native_check(native-kingdoms-update-report ${Python3_EXECUTABLE}
        "${report_check}" --tool $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>)
      if(TEST native-kingdoms-update-report)
        set_tests_properties(native-kingdoms-update-report PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
        if(IS_DIRECTORY "${OA_GAME_DIR}")
          add_test(NAME native-games-update-report COMMAND ${Python3_EXECUTABLE}
            "${report_check}" --tool $<TARGET_FILE:oa-tool> --totala-dir "${OA_GAME_DIR}"
            $<TARGET_FILE:oa-game>)
          set_tests_properties(native-games-update-report PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77
            ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
        endif()
      endif()
    endif()
    # A release downloaded with a pause, installed by oa-update into a plain
    # folder, Kingdoms started again, and the kept version put back.
    if(TARGET oa-tool AND TARGET oa-update AND OA_SELF_UPDATE AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
      oa_add_kingdoms_native_check(native-kingdoms-update-install ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_update_install.py"
        --tool $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>)
      if(TEST native-kingdoms-update-install)
        # A game built for the native update checks launches the helper beside it.
        add_dependencies(oa-game oa-update)
        set_tests_properties(native-kingdoms-update-install PROPERTIES TIMEOUT 300)
        set(rollback_check "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_rollback.py")
        oa_add_kingdoms_native_check(native-kingdoms-rollback-no-profile ${Python3_EXECUTABLE}
          "${rollback_check}" $<TARGET_FILE:oa-game>)
        set(window_check "${PROJECT_SOURCE_DIR}/src/ui/oa-layer/tests/check_native_windows.py")
        foreach(part library updates dialogs welcome)
          oa_add_kingdoms_native_check(native-kingdoms-windows-${part} ${Python3_EXECUTABLE}
            "${window_check}" $<TARGET_FILE:oa-game> $<TARGET_FILE:oa-tool> kingdoms ${part})
          set_tests_properties(native-kingdoms-windows-${part} PROPERTIES TIMEOUT 120)
          if(IS_DIRECTORY "${OA_GAME_DIR}")
            add_test(NAME native-totala-windows-${part} COMMAND ${Python3_EXECUTABLE}
              "${window_check}" $<TARGET_FILE:oa-game> $<TARGET_FILE:oa-tool> totala ${part})
            set_tests_properties(native-totala-windows-${part} PROPERTIES TIMEOUT 120
              ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR}")
          endif()
        endforeach()
        if(IS_DIRECTORY "${OA_GAME_DIR}" AND EXISTS "${oa_kingdoms_demo}/demo.hpi")
          add_test(NAME native-games-windows-demo COMMAND ${Python3_EXECUTABLE}
            "${window_check}" $<TARGET_FILE:oa-game> $<TARGET_FILE:oa-tool> totala demo)
          set_tests_properties(native-games-windows-demo PROPERTIES TIMEOUT 120
            ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR};OA_KINGDOMS_DEMO_DIR=${oa_kingdoms_demo}")
        endif()
        if(IS_DIRECTORY "${OA_GAME_DIR}")
          add_test(NAME native-games-rollback-library COMMAND ${Python3_EXECUTABLE}
            "${rollback_check}" $<TARGET_FILE:oa-game> --totala-dir "${OA_GAME_DIR}")
          set_tests_properties(native-games-rollback-library PROPERTIES TIMEOUT 240
            ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
        endif()
        set_tests_properties(native-kingdoms-rollback-no-profile PROPERTIES TIMEOUT 180)
      endif()
    endif()
    # Settings over the main menu, a battle's menu and exit panel and the menu
    # looked at before a game, in three windows: Cancel, OK, the page of keys,
    # and the scale Interface size gives the dialog, which HUD scaling leaves.
    oa_add_kingdoms_native_check(native-kingdoms-game-surface ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_settings.py" --surface
      $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-game-surface)
      set_tests_properties(native-kingdoms-game-surface PROPERTIES TIMEOUT 300 PROCESSORS 6)
    endif()
    # What Settings' rows say and do: the renderer's line, the game's files
    # over Game Content's buttons, the Classic look, a language as it is
    # chosen, and no row that does nothing in Kingdoms.
    oa_add_kingdoms_native_check(native-kingdoms-settings-rows ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_settings.py" --rows
      $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-settings-rows)
      set_tests_properties(native-kingdoms-settings-rows PROPERTIES TIMEOUT 240 PROCESSORS 3)
    endif()
    # A video of a run (--capture-video), made by the installed ffmpeg and
    # played back: the menu, the way into a battle, the battle and its sound;
    # an encoder that stops, and with both games installed a switch, which
    # ends the video. Without ffmpeg it is skipped.
    oa_add_kingdoms_native_check(native-kingdoms-capture ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_capture.py" ${oa_kingdoms_both}
      $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-capture)
      set_tests_properties(native-kingdoms-capture PROPERTIES TIMEOUT 300 PROCESSORS 4
        SKIP_RETURN_CODE 77)
    endif()
    oa_add_kingdoms_native_check(native-kingdoms-card-battle ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_display.py" --card
      $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-card-battle)
      set_tests_properties(native-kingdoms-card-battle PROPERTIES TIMEOUT 300 PROCESSORS 3)
    endif()
    oa_add_kingdoms_native_check(native-kingdoms-join ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_join.py"
      --home "${oa_kingdoms_checks}/join-home"
      ${oa_kingdoms_window}
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    if(TEST native-kingdoms-join)
      set_tests_properties(native-kingdoms-join PROPERTIES TIMEOUT 180)
    endif()
    # A build without HarfBuzz does not shape text, and offers no pack that needs it.
    set(oa_kingdoms_shaping)
    if(TARGET harfbuzz::harfbuzz)
      set(oa_kingdoms_shaping --shaping)
    endif()
    oa_add_kingdoms_native_check(native-kingdoms-language-pack ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_language_pack.py"
      --home "${oa_kingdoms_checks}/language-pack-home"
      --packs "${CMAKE_CURRENT_SOURCE_DIR}/../ui/language/tests/packs"
      ${oa_kingdoms_shaping}
      ${oa_kingdoms_window}
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check)
    if(TEST native-kingdoms-language-pack)
      set_tests_properties(native-kingdoms-language-pack PROPERTIES TIMEOUT 180)
    endif()
    # Each host and the guest need a separate loopback address.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      oa_add_kingdoms_native_check(native-kingdoms-game-search ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_game_search.py" $<TARGET_FILE:oa-game>)
      if(TEST native-kingdoms-game-search)
        set_tests_properties(native-kingdoms-game-search PROPERTIES TIMEOUT 300)
        oa_kingdoms_corpus_tests(native-kingdoms-game-search)
      endif()
    endif()
    # A host and a guest, each a program of its own, enter one battle room
    # through the menus and play 2400 ticks with --give-orders: both place
    # every player at the start the host drew, each sends its monarch
    # against the other's, and the two monarchs meet and hurt each other.
    # Both record the match, and both recordings play to the same end.
    oa_add_kingdoms_native_check(native-kingdoms-lan-match ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_lan_match.py"
      --scratch "${oa_kingdoms_checks}/lan-match" --ticks 2400 --fight --record
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check)
    if(TEST native-kingdoms-lan-match)
      set_tests_properties(native-kingdoms-lan-match PROPERTIES TIMEOUT 600)
    endif()
    # Each of the two games seats a computer player by a click on an empty row's
    # name and runs it, so four players start the match. Both computers build,
    # and each game ends with the same units of every player.
    oa_add_kingdoms_native_check(native-kingdoms-lan-computers ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_lan_computers.py"
      --scratch "${oa_kingdoms_checks}/lan-computers" --ticks 2400
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check)
    if(TEST native-kingdoms-lan-computers)
      set_tests_properties(native-kingdoms-lan-computers PROPERTIES TIMEOUT 600)
    endif()
    # The host turns every setting of the room, in one match with the left mouse button, in
    # one with the right and in one with the keys, while the guest tries to. Both games start
    # with the host's settings.
    oa_add_kingdoms_native_check(native-kingdoms-room-rules ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_room_rules.py"
      --scratch "${oa_kingdoms_checks}/room-rules"
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check)
    if(TEST native-kingdoms-room-rules)
      set_tests_properties(native-kingdoms-room-rules PROPERTIES TIMEOUT 300)
    endif()
    # Three games play a map whose script gives each player an army and more men as time goes
    # by, and end with the same units. On a map whose text gives the two players different armies
    # the host has the first player's, whatever the seed. The box that turns the script off works,
    # and it stays clear on a map without one.
    oa_add_kingdoms_native_check(native-kingdoms-map-scripts ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_map_scripts.py"
      --scratch "${oa_kingdoms_checks}/map-scripts"
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check)
    if(TEST native-kingdoms-map-scripts)
      set_tests_properties(native-kingdoms-map-scripts PROPERTIES TIMEOUT 300)
    endif()
    # The host of a room of three puts one guest out and plays the other. The guest who was
    # put out is told so and comes back to the list of games.
    oa_add_kingdoms_native_check(native-kingdoms-room-reject ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_room_reject.py"
      --scratch "${oa_kingdoms_checks}/room-reject"
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    if(TEST native-kingdoms-room-reject)
      set_tests_properties(native-kingdoms-room-reject PROPERTIES TIMEOUT 300)
    endif()
    # The host leaves two matches before they are over and the guest two others, beaten
    # or with every unit standing. The other player wins all four.
    oa_add_kingdoms_native_check(native-kingdoms-lan-beaten ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_lan_beaten.py"
      --scratch "${oa_kingdoms_checks}/lan-beaten"
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check)
    if(TEST native-kingdoms-lan-beaten)
      set_tests_properties(native-kingdoms-lan-beaten PROPERTIES TIMEOUT 600)
    endif()
    # The host queues three buildings with Shift held. Both games play on and record the same units.
    oa_add_kingdoms_native_check(native-kingdoms-lan-queued-buildings ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_lan_queued_buildings.py"
      --scratch "${oa_kingdoms_checks}/lan-queued-buildings"
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    if(TEST native-kingdoms-lan-queued-buildings)
      set_tests_properties(native-kingdoms-lan-queued-buildings PROPERTIES TIMEOUT 600)
    endif()
    # The guest's recording of a game the original Kingdoms hosted, both monarchs moved and
    # hurt. The digest is the one the guest printed when the live game ended.
    oa_add_kingdoms_native_check(native-kingdoms-playback-original-hosts ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_playback.py"
      --home "${oa_kingdoms_checks}/playback-original-hosts"
      --recording "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/original-hosts-game.tkd"
      5000 1b963c553aca5f76
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    if(TEST native-kingdoms-playback-original-hosts)
      set_tests_properties(native-kingdoms-playback-original-hosts PROPERTIES TIMEOUT 120)
    endif()
    # Two live matches whose guests go away: one guest falls silent and is
    # counted down and dropped, the other's connection closes. The silent one
    # takes the 50 seconds the rule gives it. It stops a process by signal.
    if(UNIX)
      oa_add_kingdoms_native_check(native-kingdoms-lan-failure ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_lan_failure.py"
        --scratch "${oa_kingdoms_checks}/lan-failure"
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    endif()
    if(TEST native-kingdoms-lan-failure)
      set_tests_properties(native-kingdoms-lan-failure PROPERTIES TIMEOUT 300)
    endif()
    # Live matches of three and of four players entered from the menus; the
    # host's window closes and the others agree on the new host and play on.
    if(UNIX)
      oa_add_kingdoms_native_check(native-kingdoms-lan-players ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_lan_players.py"
        --scratch "${oa_kingdoms_checks}/lan-players"
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    endif()
    if(TEST native-kingdoms-lan-players)
      set_tests_properties(native-kingdoms-lan-players PROPERTIES TIMEOUT 300)
    endif()
    # Live matches whose pause, speed, defeat and map transfer records must be
    # the ones two copies of the original game send.
    if(UNIX)
      oa_add_kingdoms_native_check(native-kingdoms-lan-captures ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_lan_captures.py"
        --scratch "${oa_kingdoms_checks}/lan-captures"
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    endif()
    if(TEST native-kingdoms-lan-captures)
      set_tests_properties(native-kingdoms-lan-captures PROPERTIES TIMEOUT 400)
    endif()
    # A guest downloads the room's map while a mod and a mutator made for it are played.
    if(UNIX)
      oa_add_kingdoms_native_check(native-kingdoms-room-map ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_room_map.py"
        --scratch "${oa_kingdoms_checks}/room-map"
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    endif()
    if(TEST native-kingdoms-room-map)
      set_tests_properties(native-kingdoms-room-map PROPERTIES TIMEOUT 300)
    endif()
    # A network battle's menu, Control, statistics and the list of games after it.
    if(UNIX)
      oa_add_kingdoms_native_check(native-kingdoms-network-menu ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_network_menu.py"
        --scratch "${oa_kingdoms_checks}/network-menu"
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    endif()
    if(TEST native-kingdoms-network-menu)
      set_tests_properties(native-kingdoms-network-menu PROPERTIES TIMEOUT 400)
    endif()
    # A beaten player is asked whether to watch a battle that goes on, or told to stay.
    if(UNIX)
      oa_add_kingdoms_native_check(native-kingdoms-watch-question ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_watch_question.py"
        --scratch "${oa_kingdoms_checks}/watch-question"
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    endif()
    if(TEST native-kingdoms-watch-question)
      set_tests_properties(native-kingdoms-watch-question PROPERTIES TIMEOUT 400)
    endif()
    # The same two games, each clicking its monarch and ordering it to open
    # ground, first headless and then in a window on the dummy driver: the
    # click selects and orders in both, and each order moves the monarch's
    # copy on the other game.
    oa_add_kingdoms_native_check(native-kingdoms-headless-click ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_headless_click.py"
      --scratch "${oa_kingdoms_checks}/headless-click"
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    if(TEST native-kingdoms-headless-click)
      set_tests_properties(native-kingdoms-headless-click PROPERTIES TIMEOUT 600)
    endif()
    oa_kingdoms_hosting_checks(native-kingdoms-lan-match native-kingdoms-lan-computers
      native-kingdoms-lan-beaten native-kingdoms-map-scripts
      native-kingdoms-lan-failure native-kingdoms-lan-players native-kingdoms-lan-captures
      native-kingdoms-headless-click native-kingdoms-room-map
      native-kingdoms-network-menu native-kingdoms-watch-question)

    # Actual placement comes from the seeded pool and the filtered unit table.
    # A separate ground capture remains available before battle composition.
    set(oa_match_roster
      "Total Annihilation: Kingdoms\nArchives mounted: 16\n"
      "Terrain: Abnar's Terrace, 288x224 cells\nStartPos1: 37,190 cells\n"
      "Loading screen: 41% to 75%, movie picture 154 of 234\n"
      "Skirmish setup: 8 sides, 203 unit types, 31 feature types\n"
      "Unit pool: 1501 slots, 150 per seat, one spare\n"
      "Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, "
      "definition ARAKING #14, max health 16000\n"
      "Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, "
      "definition TARNECRO #125, max health 16000\n"
    )
    set(oa_match_setup ${oa_match_roster}
      "Setup SHA-256: df4b71d10d0db7157c4a24e3c6c70ef93012178690422fdfa7ce8c35c6a56107\n")
    set(oa_match_ground
      "Start 1 ground height: 62\nStart 2 ground height: 62\n"
      "Match types: 70, ARAKING #14, TARNECRO #59\n"
    )
    set(oa_match_terrain
      "Loading: Player / AI Matt, acknowledgements 1,1, gate 1\n"
      "Terrain loaded: 208 sections, 64512 plots, 16128 sight words.\n"
      "Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.\n"
      "Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.\n"
      "Match phase: 3\n"
    )
    set(oa_match_loading ${oa_match_ground} "Play area: 1152x912 pixels.\n" ${oa_match_terrain})
    set(oa_match_commanders
      "LIVE slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
      "LIVE slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000\n"
      "Requested match seed: 7\n")
    oa_add_kingdoms_native_check(native-kingdoms-campaign ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_campaign.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
    # Some forty games one after another: three minutes on a quiet machine.
    if(TEST native-kingdoms-campaign)
      set_tests_properties(native-kingdoms-campaign PROPERTIES TIMEOUT 900)
    endif()
    # The players of the installed game and the player's own, and Delete's box.
    foreach(part IN ITEMS installed won delete campaigns chapters skirmishes)
      oa_add_kingdoms_native_check(native-kingdoms-players-${part} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_players.py" ${part}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
      if(TEST native-kingdoms-players-${part})
        set_tests_properties(native-kingdoms-players-${part} PROPERTIES TIMEOUT 300)
      endif()
    endforeach()
    # The first Darien chapter and a skirmish, each opened from the main menu,
    # under the peak resident memory measured for them on a 64-bit Linux build
    # plus 8 MiB (KiB). Other builds lay memory out differently.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT OA_SANITIZERS)
      oa_add_kingdoms_native_check(native-kingdoms-campaign-memory ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_campaign_memory.py" 138192 132000
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
      # A battle in Software with a graphics pack installed and turned off,
      # inside the 256 MiB of the smallest machine (KiB).
      oa_add_kingdoms_native_check(native-kingdoms-low-memory ${Python3_EXECUTABLE}
        "${CMAKE_SOURCE_DIR}/tools/check_native_low_memory.py" 262144 araking
        $<TARGET_FILE:oa-game> --game kingdoms --terrain "Abnar's Terrace" --resolution 640x480
        --match-ticks 300 --seed 1 --headless-check --skip-intro --mute)
    endif()
    # A live order around an obstacle. The picture and digest pins stay as they are.
    oa_add_kingdoms_native_check(native-kingdoms-path-darien ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_path.py" darien
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
    oa_add_kingdoms_native_check(native-kingdoms-path-skirmish ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_path.py" skirmish
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
    if(TEST native-kingdoms-path-darien)
      set_tests_properties(native-kingdoms-path-darien PROPERTIES TIMEOUT 600)
    endif()
    if(TEST native-kingdoms-path-skirmish)
      set_tests_properties(native-kingdoms-path-skirmish PROPERTIES TIMEOUT 600)
    endif()

    set(oa_setup_report ${oa_match_setup} ${oa_match_loading} ${oa_match_commanders})
    set(oa_setup_path "${oa_kingdoms_checks}/skirmish")
    file(WRITE "${oa_setup_path}.txt" ${oa_setup_report}
      "Ticks run: 0 of 0. No simulation digest.\n")
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-setup ${oa_kingdoms_start_check}
      --status 0 --stdout "${oa_setup_path}.txt" --home "${oa_setup_path}-home"
      ${oa_kingdoms_window}
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
      --terrain "Abnar's Terrace" --match-ticks 0 --seed 7)
    oa_add_kingdoms_native_check(native-kingdoms-mutators ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_mutators.py"
      $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-mutators)
      set_tests_properties(native-kingdoms-mutators PROPERTIES TIMEOUT 600)
    endif()
    # Each player sees its own contacts. The first radar refresh also changes
    # the visibility flags in the unit records used by the replay hashes.
    # Exercise both the autonomous builder and an explicit local move through arrival.
    file(WRITE "${oa_setup_path}-replay.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Abnar's Terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, definition TARNECRO #125, max health 16000
Setup SHA-256: df4b71d10d0db7157c4a24e3c6c70ef93012178690422fdfa7ce8c35c6a56107
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 1152x912 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
LIVE slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
Requested match seed: 7
Tick 100: state cb11fe85, units 2, players 2, projectiles 0
FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
FINAL slot 244 TARNECRO #59 XYZ 230109012,4063232,35483622 facing 57901 health 16000
SEARCH worked 1 seeds 1 expansions 59
Ticks run: 100 of 100.
]==])
    set(oa_move_order
      "MOVE slot 127 Move_Ground target XYZ 42991616,4063232,199229440\n")
    set(oa_move_start ${oa_move_order}
      "Tick 100: state 3aca4a62, units 2, players 2, projectiles 0\n")
    set(oa_move_end
      "FINAL slot 127 ARAKING #14 XYZ 42555000,4063232,199304480 facing 50906 health 16000\n"
      "FINAL slot 244 TARNECRO #59 XYZ 229252917,4063232,34868231 facing 59844 health 16000\n"
      "MOVE slot 127 final XYZ 42555000,4063232,199304480 arrived at tick 41\n")
    file(WRITE "${oa_setup_path}-move.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Abnar's Terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, definition TARNECRO #125, max health 16000
Setup SHA-256: df4b71d10d0db7157c4a24e3c6c70ef93012178690422fdfa7ce8c35c6a56107
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 1152x912 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
LIVE slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
Requested match seed: 7
MOVE slot 127 Move_Ground target XYZ 42991616,4063232,199229440
Tick 100: state 84845b20, units 2, players 2, projectiles 0
FINAL slot 127 ARAKING #14 XYZ 42555000,4063232,199304480 facing 50906 health 16000
FINAL slot 244 TARNECRO #59 XYZ 230109012,4063232,35483622 facing 57901 health 16000
MOVE slot 127 final XYZ 42555000,4063232,199304480 arrived at tick 41
SEARCH worked 2 seeds 1 expansions 59
Ticks run: 100 of 100.
]==])
    # Carry the computer's first structure through completion and worker cleanup.
    set(oa_construction_ticks
      "Tick 100: state 0b808193, units 2, players 2, projectiles 0\n"
      "Tick 200: state c865d6e0, units 2, players 2, projectiles 0\n"
      "Tick 300: state 2c982b09, units 2, players 2, projectiles 0\n"
      "Tick 400: state 6091d07f, units 2, players 2, projectiles 0\n"
      "Tick 500: state 17a18c82, units 2, players 2, projectiles 0\n"
      "Tick 600: state 50a13b7f, units 2, players 2, projectiles 0\n"
      "Tick 700: state 1db47c46, units 2, players 2, projectiles 0\n"
      "Tick 800: state b9f0acab, units 2, players 2, projectiles 0\n"
      "Tick 900: state 69532812, units 2, players 2, projectiles 0\n"
      "Tick 1000: state 5970e480, units 2, players 2, projectiles 0\n"
      "Tick 1100: state 00cbebca, units 2, players 2, projectiles 0\n"
      "Tick 1200: state 959f92d7, units 2, players 2, projectiles 0\n"
      "Tick 1300: state e557efa9, units 2, players 2, projectiles 0\n"
      "Tick 1400: state 5eac80da, units 2, players 2, projectiles 0\n"
      "Tick 1500: state 63fffe24, units 2, players 2, projectiles 0\n"
      "Tick 1600: state 296d6a68, units 2, players 2, projectiles 0\n"
      "Tick 1700: state fc762ba7, units 2, players 2, projectiles 0\n")
    file(WRITE "${oa_setup_path}-construction.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Abnar's Terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, definition TARNECRO #125, max health 16000
Setup SHA-256: df4b71d10d0db7157c4a24e3c6c70ef93012178690422fdfa7ce8c35c6a56107
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 1152x912 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
LIVE slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
Requested match seed: 7
Tick 100: state cb11fe85, units 2, players 2, projectiles 0
Tick 200: state e84a62bc, units 3, players 2, projectiles 0
Tick 300: state 4257c4cc, units 3, players 2, projectiles 0
Tick 400: state 924ff7be, units 4, players 2, projectiles 0
Tick 500: state 5ba5cf34, units 3, players 2, projectiles 0
Tick 600: state c6f1d4bf, units 3, players 2, projectiles 0
Tick 700: state f35c084a, units 3, players 2, projectiles 0
Tick 800: state d7dc1540, units 3, players 2, projectiles 0
Tick 900: state dca388f2, units 3, players 2, projectiles 0
Tick 1000: state a71e13d9, units 3, players 2, projectiles 0
Tick 1100: state d77be1b3, units 3, players 2, projectiles 0
Tick 1200: state 68487fd9, units 3, players 2, projectiles 0
Tick 1300: state ceec9e44, units 3, players 2, projectiles 0
Tick 1400: state 8059424b, units 3, players 2, projectiles 0
Tick 1500: state 93ec82d1, units 3, players 2, projectiles 0
Tick 1600: state ebfbc0c3, units 3, players 2, projectiles 0
Tick 1700: state 1e2d512f, units 3, players 2, projectiles 0
FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
FINAL slot 231 TARCASTL #40 XYZ 209715200,4063232,30408704 facing 34090 health 14930
FINAL slot 244 TARNECRO #59 XYZ 215439065,4063232,34598446 facing 9793 health 16000
SEARCH worked 2 seeds 2 expansions 77
Ticks run: 1700 of 1700.
]==])
    file(WRITE "${oa_setup_path}-production.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Abnar's Terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, definition TARNECRO #125, max health 16000
Setup SHA-256: df4b71d10d0db7157c4a24e3c6c70ef93012178690422fdfa7ce8c35c6a56107
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 1152x912 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
LIVE slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
Requested match seed: 7
Tick 100: state cb11fe85, units 2, players 2, projectiles 0
Tick 200: state e84a62bc, units 3, players 2, projectiles 0
Tick 300: state 4257c4cc, units 3, players 2, projectiles 0
Tick 400: state 924ff7be, units 4, players 2, projectiles 0
Tick 500: state 5ba5cf34, units 3, players 2, projectiles 0
Tick 600: state c6f1d4bf, units 3, players 2, projectiles 0
Tick 700: state f35c084a, units 3, players 2, projectiles 0
Tick 800: state d7dc1540, units 3, players 2, projectiles 0
Tick 900: state dca388f2, units 3, players 2, projectiles 0
Tick 1000: state a71e13d9, units 3, players 2, projectiles 0
Tick 1100: state d77be1b3, units 3, players 2, projectiles 0
Tick 1200: state 68487fd9, units 3, players 2, projectiles 0
Tick 1300: state ceec9e44, units 3, players 2, projectiles 0
Tick 1400: state 8059424b, units 3, players 2, projectiles 0
Tick 1500: state 93ec82d1, units 3, players 2, projectiles 0
Tick 1600: state ebfbc0c3, units 3, players 2, projectiles 0
Tick 1700: state 1e2d512f, units 3, players 2, projectiles 0
Tick 1800: state c72ece46, units 3, players 2, projectiles 0
Tick 1900: state 5c70cc64, units 3, players 2, projectiles 0
Tick 2000: state e1c84bf9, units 4, players 2, projectiles 0
Tick 2100: state a6724cac, units 5, players 2, projectiles 0
Tick 2200: state 95a6b38a, units 5, players 2, projectiles 0
Tick 2300: state 5a241346, units 5, players 2, projectiles 0
Tick 2400: state ed7292c9, units 5, players 2, projectiles 0
Tick 2500: state fe634dd7, units 5, players 2, projectiles 0
Tick 2600: state 4287f7a0, units 5, players 2, projectiles 0
Tick 2700: state 980294b7, units 6, players 2, projectiles 0
Tick 2800: state efc8e4d5, units 6, players 2, projectiles 0
Tick 2900: state 792c0a13, units 6, players 2, projectiles 0
Tick 3000: state 02254d54, units 7, players 2, projectiles 0
FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
FINAL slot 178 TARBLACK #37 XYZ 193006423,4128768,33622871 facing 40960 health 1700
FINAL slot 213 TARZOM #70 XYZ 211212806,4849664,48329765 facing 44523 health 1111
FINAL slot 231 TARCASTL #40 XYZ 209715200,4063232,30408704 facing 34090 health 16558
FINAL slot 244 TARNECRO #59 XYZ 216832251,4063232,44403435 facing 57544 health 16000
FINAL slot 247 TARCAGE #38 XYZ 207093760,4849664,54001664 facing 32768 health 4608
FINAL slot 281 TARGARG #46 XYZ 209707682,4063232,38784683 facing 32768 health 39
SEARCH worked 17 seeds 14 expansions 1100
Ticks run: 3000 of 3000.
]==])
    function(oa_skirmish_replay_check mode ticks digest)
      set(path "${oa_setup_path}-${mode}")
      oa_add_kingdoms_native_check(native-kingdoms-skirmish-${mode} ${oa_kingdoms_start_check}
        --status 0 --stdout "${path}.txt" --home "${path}-home"
        --trace "${path}.oat" "${digest}" ${oa_kingdoms_window}
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
        --terrain "Abnar's Terrace" --match-ticks ${ticks} --seed 7 --trace-digest "${path}.oat" ${ARGN})
    endfunction()
    oa_skirmish_replay_check(replay 100 7124993a08c9bcdd0faa077bf867bd0553d0521d053f5dddb684d358fb8e85d8)
    set(oa_move_digest 408a950d5faa405b1e35c944569b5719718f992d5076363cc54ff7cefd3b04ad)
    oa_skirmish_replay_check(move 100 ${oa_move_digest} --give-orders)
    oa_skirmish_replay_check(construction 1700
      c1252161fd497b825ec88b61fec69f5bc0bf9ed77e996b55964fefa1ac0b20ca)
    oa_skirmish_replay_check(production 3000
      73f72463f0cc06fb839fd01a6f0040d9698fe5d82f713f8c4dec88e357f4343d)
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-play ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    foreach(match IN ITEMS huntress construction early-tower march defeat)
      oa_add_kingdoms_native_check(native-kingdoms-match-trace-${match} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_match_trace.py" ${match} $<TARGET_FILE:oa-game>)
    endforeach()
    # A battle, a network match and a recording are the same wherever their players look.
    foreach(view IN ITEMS skirmish network)
      oa_add_kingdoms_native_check(native-kingdoms-view-${view} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_view.py" ${view}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
      if(TEST native-kingdoms-view-${view})
        set_tests_properties(native-kingdoms-view-${view} PROPERTIES TIMEOUT 600)
      endif()
    endforeach()
    oa_kingdoms_hosting_checks(native-kingdoms-view-network)
    # Openings of campaign missions beside the original game's traces.
    foreach(opening IN ITEMS sight yard effects height pose orders)
      oa_add_kingdoms_native_check(native-kingdoms-opening-${opening} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_openings.py" ${opening} $<TARGET_FILE:oa-game>)
    endforeach()
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-keys ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" --keys
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-custom-key ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" --custom-key
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-key-families ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_key_families.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    # Select Commander at Start and Self-Destruct Countdown, off and on.
    foreach(scene IN ITEMS start mission load recording network countdown)
      oa_add_kingdoms_native_check(native-kingdoms-view-hacks-${scene} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_view_hacks.py" ${scene}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    endforeach()
    oa_kingdoms_hosting_checks(native-kingdoms-view-hacks-network)
    # Game Information, the full map and Paused, in every kind of battle.
    oa_add_kingdoms_native_check(native-kingdoms-battle-pages ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_battle_pages.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    oa_add_kingdoms_native_check(native-kingdoms-battle-pages-network ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_battle_pages.py" --network
      $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    if(TEST native-kingdoms-battle-pages-network)
      set_tests_properties(native-kingdoms-battle-pages-network PROPERTIES TIMEOUT 300)
    endif()
    # A chapter's battle opens by itself under its aims, from Play, Restart and a saved battle.
    oa_add_kingdoms_native_check(native-kingdoms-mission-start ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_mission_start.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    # The player's key layout over the installed key table.
    oa_add_kingdoms_native_check(native-kingdoms-key-layouts ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_key_layouts.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    # The middle button pans the battle's view and the wheel zooms it, in each renderer.
    foreach(renderer IN ITEMS software hardware-2d full-3d)
      oa_add_kingdoms_native_check(native-kingdoms-camera-${renderer} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_camera.py" ${renderer}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
      if(TEST native-kingdoms-camera-${renderer})
        set_tests_properties(native-kingdoms-camera-${renderer} PROPERTIES TIMEOUT 600)
      endif()
    endforeach()
    # The marks of units and orders stay in place in a zoomed or turned view, in each renderer.
    foreach(renderer IN ITEMS software hardware-2d full-3d)
      oa_add_kingdoms_native_check(native-kingdoms-zoom-marks-${renderer} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_zoom_marks.py" ${renderer}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
      if(TEST native-kingdoms-zoom-marks-${renderer})
        set_tests_properties(native-kingdoms-zoom-marks-${renderer} PROPERTIES TIMEOUT 600 PROCESSORS 6)
      endif()
    endforeach()
    # A battle is zoomed out to its whole map and back, on a small map and the largest.
    foreach(renderer IN ITEMS software hardware-2d full-3d)
      oa_add_kingdoms_native_check(native-kingdoms-whole-map-${renderer} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_whole_map.py" ${renderer}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
      if(TEST native-kingdoms-whole-map-${renderer})
        set_tests_properties(native-kingdoms-whole-map-${renderer} PROPERTIES TIMEOUT 600)
      endif()
    endforeach()
    # The view holds still at every zoom from the nearest to the whole map.
    foreach(renderer IN ITEMS software hardware-2d full-3d)
      oa_add_kingdoms_native_check(native-kingdoms-still-view-${renderer} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_still_view.py" ${renderer}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
      if(TEST native-kingdoms-still-view-${renderer})
        set_tests_properties(native-kingdoms-still-view-${renderer} PROPERTIES TIMEOUT 600 PROCESSORS 8)
      endif()
    endforeach()
    # What the player looks at stays in view when the view is moved while its zoom still eases.
    oa_add_kingdoms_native_check(native-kingdoms-moving-view ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_moving_view.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    if(TEST native-kingdoms-moving-view)
      set_tests_properties(native-kingdoms-moving-view PROPERTIES TIMEOUT 600 PROCESSORS 8)
    endif()
    # Escape takes back an order, then the selection, then opens the menu.
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-escape ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_key_families.py" --escape
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-console ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_console.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    # Each of these runs its battles together, up to four at once.
    set(console_checks native-kingdoms-skirmish-console)
    foreach(part commands names radar poster profile card battle stats)
      oa_add_kingdoms_native_check(native-kingdoms-skirmish-console-${part} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_console.py" --${part}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
      list(APPEND console_checks native-kingdoms-skirmish-console-${part})
    endforeach()
    foreach(check IN LISTS console_checks)
      if(TEST ${check})
        set_tests_properties(${check} PROPERTIES TIMEOUT 600 PROCESSORS 3)
      endif()
    endforeach()
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-order-marks ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_order_marks.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    # The figures of a unit type, for a monarch of every side.
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-unit-info ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_unit_info.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    if(TEST native-kingdoms-skirmish-unit-info)
      set_tests_properties(native-kingdoms-skirmish-unit-info PROPERTIES TIMEOUT 600 PROCESSORS 3)
    endif()
    # Buildings queued with Shift held: each part plays its battle to the end of the queue.
    foreach(part IN ITEMS one three cancelled dies saved)
      oa_add_kingdoms_native_check(native-kingdoms-skirmish-queued-${part} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_queued_buildings.py" --${part}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
      if(TEST native-kingdoms-skirmish-queued-${part})
        set_tests_properties(native-kingdoms-skirmish-queued-${part} PROPERTIES TIMEOUT 600)
      endif()
    endforeach()
    # Shift ends the placing it kept, and the build buttons fade while it lasts.
    foreach(part IN ITEMS shift fade)
      oa_add_kingdoms_native_check(native-kingdoms-build-placing-${part} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_build_placing.py" --${part}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
      if(TEST native-kingdoms-build-placing-${part})
        set_tests_properties(native-kingdoms-build-placing-${part} PROPERTIES TIMEOUT 600)
      endif()
    endforeach()
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-build ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" --build
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-controls ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" --controls
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    oa_add_kingdoms_native_check(native-kingdoms-touch-overlays ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_touch_overlays.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    if(TEST native-kingdoms-touch-overlays)
      set_tests_properties(native-kingdoms-touch-overlays PROPERTIES TIMEOUT 600 PROCESSORS 4)
    endif()
    # Fingers and a pad on a battle of both sizes and views: the map, nine groups, the build ring.
    oa_add_kingdoms_native_check(native-kingdoms-touch-map ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_touch_map.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    if(TEST native-kingdoms-touch-map)
      set_tests_properties(native-kingdoms-touch-map PROPERTIES TIMEOUT 600 PROCESSORS 8)
    endif()
    # Play the Machine's room: colours, teams, sides, the unit limit, maps and Play.
    oa_add_kingdoms_native_check(native-kingdoms-battle-room ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_battle_room.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    if(TEST native-kingdoms-battle-room)
      set_tests_properties(native-kingdoms-battle-room PROPERTIES TIMEOUT 600)
    endif()
    oa_kingdoms_hosting_checks(native-kingdoms-battle-room)
    # Eight seats of 1500 units, from the room. The ceiling is on private memory, which
    # repeats to 8 KiB on a machine: the most measured on a 64-bit Linux build plus 4 MiB
    # (KiB). Resident memory also counts mapped program pages, which move by 2 MiB.
    set(oa_unit_limit_ceiling 0)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT OA_SANITIZERS)
      set(oa_unit_limit_ceiling 121568)
    endif()
    oa_add_kingdoms_native_check(native-kingdoms-unit-limit ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_unit_limit.py"
      46a93a14242ee3bf7d6d7a7d5ca2aa10b83a418d932073db7a831f1cf2a676c9 ${oa_unit_limit_ceiling}
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
    if(TEST native-kingdoms-unit-limit)
      set_tests_properties(native-kingdoms-unit-limit PROPERTIES TIMEOUT 600)
    endif()
    # Main menu to a started skirmish, and back out of the setup, with pad buttons alone.
    oa_add_kingdoms_native_check(native-kingdoms-pad-menus ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_pad_menus.py" $<TARGET_FILE:oa-game>)
    # The mutator and brain pickers over the rooms: a skirmish plays what was
    # chosen with the pointer, and so do two machines when the host's list
    # changes with the guest already in the room.
    if(UNIX)
      oa_add_kingdoms_native_check(native-kingdoms-pickers ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_pickers.py"
        --scratch "${oa_kingdoms_checks}/pickers"
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    endif()
    if(TEST native-kingdoms-pickers)
      set_tests_properties(native-kingdoms-pickers PROPERTIES TIMEOUT 300 PROCESSORS 4)
    endif()
    oa_kingdoms_hosting_checks(native-kingdoms-pickers)
    foreach(route IN ITEMS mind-control conversion both-computers recording)
      set(name native-kingdoms-skirmish-${route})
      oa_add_kingdoms_native_check(${name} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" --${route}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
      if(TEST ${name})
        set_tests_properties(${name} PROPERTIES TIMEOUT 120)
      endif()
    endforeach()
    function(oa_skirmish_opening group case)
      set(name native-kingdoms-skirmish-${group}-${case})
      oa_add_kingdoms_native_check(${name} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_sides.py" ${case}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
      if(TEST ${name})
        set_tests_properties(${name} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
      endif()
    endfunction()
    foreach(side IN ITEMS aramon taros veruna zhon creon)
      oa_skirmish_opening(side ${side})
    endforeach()
    foreach(kind IN ITEMS land water largest iron-plague package)
      oa_skirmish_opening(map ${kind})
    endforeach()
    file(WRITE "${oa_setup_path}-ticks.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Abnar's Terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, definition TARNECRO #125, max health 16000
Setup SHA-256: df4b71d10d0db7157c4a24e3c6c70ef93012178690422fdfa7ce8c35c6a56107
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 1152x912 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
LIVE slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
Requested match seed: 7
Tick 100: state cb11fe85, units 2, players 2, projectiles 0
Tick 200: state e84a62bc, units 3, players 2, projectiles 0
Model slot 127 at 576,465 layers 556,429..595,484 empty shadow projected
FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
FINAL slot 244 TARNECRO #59 XYZ 226862375,4063232,34475444 facing 16643 health 16000
FINAL slot 265 tarlode #54 XYZ 232783872,4194304,30408704 facing 32768 health 0
SEARCH worked 2 seeds 2 expansions 77
Panel BottomBar at 0,911 size 1152x49 state 1
Panel UnitMenu at 1152,608 size 128x352 state 0
Battle view: 1280x960 at 16,2544 pixels, visible units: 1.
Mixed shroud cells: 58.
Ticks run: 200 of 200.
]==])
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-ticks ${oa_kingdoms_start_check}
      --trace "${oa_setup_path}.oat" d85af717e7606e68d3120563f295cd26beb9da756e297fdc64db76e47b1c796f
      --status 0 --stdout "${oa_setup_path}-ticks.txt" --home "${oa_setup_path}-ticks-home"
      ${oa_kingdoms_window} --picture "${oa_setup_path}.ppm" --size 1280x960
      --sha256 037d7a0e0e498de2b9f8fd05dc9be14fcf0b859e844536c3c968cbf562ebcf6d
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
      --terrain "Abnar's Terrace" --match-ticks 200 --seed 7 --trace-digest "${oa_setup_path}.oat"
      --snapshot "${oa_setup_path}.ppm")

    # Drawing a battle steps no tick: the frozen desktop, a camera turn and a
    # ladder readback leave the trace of the headless move check above.
    set(oa_frame_digest 408a950d5faa405b1e35c944569b5719718f992d5076363cc54ff7cefd3b04ad)
    set(oa_frame_loading ${oa_match_ground} "Play area: 512x432 pixels.\n" ${oa_match_terrain})
    set(oa_frame_setup ${oa_match_setup} ${oa_frame_loading} ${oa_match_commanders})
    set(oa_panel_positions
      "Panel BottomBar at 0,431 size 512x49 state 1\nPanel UnitMenu at 512,128 size 128x352 state ")
    set(oa_player_view
      "Battle view: 640x480 at 336,2824 pixels, visible units: 1.\n")
    set(oa_frame_panels "${oa_panel_positions}0\n" ${oa_player_view})
    # What a battle on the card differs from Software by. The check reads the
    # counts of drawn things and of model pixels as N.
    set(oa_card_ladder
      "Blend rule: outside it 0 opaque, 0 blended and N mesh pixels of N, 0 on a seam.\n"
      "Renderer ladder: full-3d, 0 pixels outside the blend rule.\n")
    # Software smooths a finished structure while the game's AntiAlias option
    # is on, and the card does not. These scenes show one: their picture is
    # Software's with the option on, and the card is compared with it off.
    set(oa_smoothed_scenes complete product wall tower fire gate wreck)
    set(oa_frame_ladder
      "Renderer: software (software)\n"
      "Renderer ladder: software, 0 differing pixels.\n"
      "Renderer ladder: hardware-2d, 0 differing pixels.\n" ${oa_card_ladder})
    file(WRITE "${oa_setup_path}-frame-0.txt" ${oa_frame_setup}
      "Model slot 127 at 256,185 layers 236,149..275,218 empty shadow projected\n"
      ${oa_frame_panels} "Mixed shroud cells: 0.\n" ${oa_frame_ladder} "Ticks run: 0 of 0. No simulation digest.\n")
    file(WRITE "${oa_setup_path}-frame-100.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Abnar's Terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, definition TARNECRO #125, max health 16000
Setup SHA-256: df4b71d10d0db7157c4a24e3c6c70ef93012178690422fdfa7ce8c35c6a56107
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 512x432 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
LIVE slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
Requested match seed: 7
MOVE slot 127 Move_Ground target XYZ 42991616,4063232,199229440
Tick 100: state 84845b20, units 2, players 2, projectiles 0
Model slot 127 at 313,186 layers 290,141..357,208 empty shadow projected
FINAL slot 127 ARAKING #14 XYZ 42555000,4063232,199304480 facing 50906 health 16000
FINAL slot 244 TARNECRO #59 XYZ 230109012,4063232,35483622 facing 57901 health 16000
MOVE slot 127 final XYZ 42555000,4063232,199304480 arrived at tick 41
SEARCH worked 2 seeds 1 expansions 59
Panel BottomBar at 0,431 size 512x49 state 1
Panel UnitMenu at 512,128 size 128x352 state 0
Battle view: 640x480 at 336,2824 pixels, visible units: 1.
Mixed shroud cells: 65.
Renderer: software (software)
Renderer ladder: software, 0 differing pixels.
Renderer ladder: hardware-2d, 0 differing pixels.
Blend rule: outside it 0 opaque, 0 blended and N mesh pixels of N, 0 on a seam.
Renderer ladder: full-3d, 0 pixels outside the blend rule.
Ticks run: 100 of 100.
]==])
    function(oa_skirmish_frame_check map name ticks digest trace_digest report)
      set(path "${oa_setup_path}-frame-${name}")
      set(trace_check)
      set(order)
      set(compare --check-renderer-ladder)
      if(name IN_LIST oa_smoothed_scenes)
        set(compare)
      endif()
      if(ticks GREATER 0)
        set(trace_check --trace "${path}.oat" "${trace_digest}")
        set(order --trace-digest "${path}.oat")
        # Keep the explicit renderer runs on the same inputs and pins as the frozen frame.
        set(oa_replay_${name} "${map}" ${report} ${ticks} ${trace_digest} ${digest} ${ARGN} PARENT_SCOPE)
      endif()
      oa_add_kingdoms_native_check(native-kingdoms-skirmish-frame-${name} ${oa_kingdoms_start_check}
        --status 0 --stdout "${oa_setup_path}-frame-${report}.txt" --home "${path}-home" ${oa_kingdoms_window}
        --picture "${path}.ppm" --size 640x480 --sha256 ${digest} ${trace_check}
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
        --terrain "${map}" --resolution 640x480 --match-ticks ${ticks} --seed 7
        ${compare} --snapshot "${path}.ppm" ${order} ${ARGN})
    endfunction()
    oa_skirmish_frame_check("Abnar's Terrace" 0 0 e7dc0347f037ed42abdbcf307f17f3a51761598304f7fd854915c0b26b050a7a "" 0)
    set(oa_battle_digest 03e5a2e99865d5bec883a5a989ea65a4b432d431e0d3c5483ac2095bd9ba36a9)
    oa_skirmish_frame_check("Abnar's Terrace" 100 100 ${oa_battle_digest} ${oa_frame_digest} 100 --give-orders)
    file(WRITE "${oa_setup_path}-pointer.json"
      [=[{"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":563,"y":432}]}]}]=])
    oa_skirmish_frame_check("Abnar's Terrace" pointer 100
      e58d233cb0b2e64d0f8c9609a3df4d6eb1b06710bd7f89507edd36b58ee4a9a4
      ${oa_frame_digest} 100 --give-orders --input-events "${oa_setup_path}-pointer.json")

    if(OA_KINGDOMS_CORPUS_DIR)
      # While a recording plays, F1, the battle menu key, draws the playback menu over the battle.
      # These checks name no map: the recording gives its own. They play one corpus capture to
      # tick 200, when a full state of each recorded commander has arrived.
      set(oa_playback_recording "${OA_KINGDOMS_CORPUS_DIR}/captures/2026-12-12-two-client-tcp/host.pcap")
      set(oa_playback_battle [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: abnar's terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen players: Join 100% Host 100%
Loading screen: 41% to 75%, movie picture 154 of 234
Recorded setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Recorded player Join: ARAMON, colour 1, slots 1-150, definition ARAKING
Recorded player Host: ARAMON, colour 0, slots 151-300, definition ARAKING
Setup SHA-256: f1277ddbd95875c7c56f0a099f52b86d406495d0deef475ff805fe361fa2519c
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 33, ARAKING #14, ARAKING #14, ARAKING #14
Recorded unit names agreed.
Play area: 512x432 pixels.
Loading: Player 0 / Join / Host, acknowledgements 1,0,0, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/abnar's terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
Watching abnar's terrace to tick 1939: 3883 records.
Requested match seed: 7
Tick 100: state 9aa6780b, units 2, players 3, projectiles 0
Tick 200: state fe1b637c, units 2, players 3, projectiles 0
FINAL slot 44 ARAKING #14 XYZ 225443840,4063232,39845888 facing 32768 health 16000
FINAL slot 252 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
Panel BottomBar at 0,431 size 512x49 state 1
Panel UnitMenu at 512,128 size 128x352 state 0
Battle view: 640x480 at 256,216 pixels, visible units: 0.
Mixed shroud cells: 0.
Ticks run: 200 of 200.
]==])
      # The picture is the drawn menu: grey diplomacy, the crown, and the Settings icon.
      file(WRITE "${oa_setup_path}-playback-menu.json"
        [=[{"steps":[{"frame":1,"events":[{"kind":"key_down","key":"F1","scancode":58,"keycode":1073741882}]}]}]=])
      file(WRITE "${oa_setup_path}-playback-menu-out.txt" "${oa_playback_battle}"
        "Playback menu oa_f2menu_replay\n"
        "OA screen oa_f2menu_replay\n")
      oa_add_kingdoms_native_check(native-kingdoms-playback-menu ${oa_kingdoms_start_check}
        --status 0 --stdout "${oa_setup_path}-playback-menu-out.txt"
        --home "${oa_setup_path}-playback-menu-home" ${oa_kingdoms_window}
        --picture "${oa_setup_path}-playback-menu.ppm" --size 640x480
        --sha256 1aae31d0e16228bc2ed79a1e3515379556e0825e95e5b4e0e02637561d75d82c
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
        --resolution 640x480 --match-ticks 200 --seed 7
        --snapshot "${oa_setup_path}-playback-menu.ppm"
        --play-demo "${oa_playback_recording}"
        --input-events "${oa_setup_path}-playback-menu.json")
      # The same F1, then Resume, Stop watching, or the Settings icon.
      file(WRITE "${oa_setup_path}-playback-resume.json"
        [=[{"steps":[{"frame":1,"events":[{"kind":"key_down","key":"F1","scancode":58,"keycode":1073741882},{"kind":"button_down","x":454,"y":212,"button":"left"},{"kind":"button_up","x":454,"y":212,"button":"left"}]}]}]=])
      file(WRITE "${oa_setup_path}-playback-resume-out.txt" "${oa_playback_battle}"
        "Playback menu oa_f2menu_replay\n"
        "OA screen oa_f2menu_replay\n"
        "OA screen battlemenusingle\n")
      oa_add_kingdoms_native_check(native-kingdoms-playback-resume ${oa_kingdoms_start_check}
        --status 0 --stdout "${oa_setup_path}-playback-resume-out.txt"
        --home "${oa_setup_path}-playback-resume-home" ${oa_kingdoms_window}
        --picture "${oa_setup_path}-playback-resume.ppm" --size 640x480
        --sha256 7158cee5b1825013a3ffbcf4116ed6ff372c0ed593ade131dc25185efdb49646
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
        --resolution 640x480 --match-ticks 200 --seed 7
        --snapshot "${oa_setup_path}-playback-resume.ppm"
        --play-demo "${oa_playback_recording}"
        --input-events "${oa_setup_path}-playback-resume.json")
      file(WRITE "${oa_setup_path}-playback-stop.json"
        [=[{"steps":[{"frame":1,"events":[{"kind":"key_down","key":"F1","scancode":58,"keycode":1073741882},{"kind":"button_down","x":274,"y":139,"button":"left"},{"kind":"button_up","x":274,"y":139,"button":"left"}]}]}]=])
      file(WRITE "${oa_setup_path}-playback-stop-out.txt" "${oa_playback_battle}"
        "Playback menu oa_f2menu_replay\n"
        "OA screen oa_f2menu_replay\n"
        "Stop watching\n"
        "OA screen mainmenu1\n")
      oa_add_kingdoms_native_check(native-kingdoms-playback-stop ${oa_kingdoms_start_check}
        --status 0 --stdout "${oa_setup_path}-playback-stop-out.txt"
        --home "${oa_setup_path}-playback-stop-home" ${oa_kingdoms_window}
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
        --resolution 640x480 --match-ticks 200 --seed 7
        --snapshot "${oa_setup_path}-playback-stop.ppm"
        --play-demo "${oa_playback_recording}"
        --input-events "${oa_setup_path}-playback-stop.json")
      file(WRITE "${oa_setup_path}-playback-oa.json"
        [=[{"steps":[{"frame":1,"events":[{"kind":"key_down","key":"F1","scancode":58,"keycode":1073741882},{"kind":"button_down","x":94,"y":212,"button":"left"},{"kind":"button_up","x":94,"y":212,"button":"left"}]}]}]=])
      file(WRITE "${oa_setup_path}-playback-oa-out.txt" "${oa_playback_battle}"
        "Playback menu oa_f2menu_replay\n"
        "OA screen oa_f2menu_replay\n"
        "OA screen oa_settings\n")
      oa_add_kingdoms_native_check(native-kingdoms-playback-oa ${oa_kingdoms_start_check}
        --status 0 --stdout "${oa_setup_path}-playback-oa-out.txt"
        --home "${oa_setup_path}-playback-oa-home" ${oa_kingdoms_window}
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
        --resolution 640x480 --match-ticks 200 --seed 7
        --snapshot "${oa_setup_path}-playback-oa.ppm"
        --play-demo "${oa_playback_recording}"
        --input-events "${oa_setup_path}-playback-oa.json")

      # Watching a relay log from the command line and from the Library: the menu
      # holds it, Resume goes on, and Stop watching returns to where it was started.
      oa_add_kingdoms_native_check(native-kingdoms-playback-relay ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_playback.py"
        --home "${oa_setup_path}-playback-relay-home" ${oa_kingdoms_window}
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
      if(TEST native-kingdoms-playback-relay)
        set_tests_properties(native-kingdoms-playback-relay PROPERTIES TIMEOUT 300)
        oa_kingdoms_corpus_tests(native-kingdoms-playback-relay)
      endif()
      # The same log plays to its end with its map in the game folder. Without the map the
      # game names the file it could not find, and the Library stays open. The
      # folders link to the installation.
      if(UNIX)
        oa_add_kingdoms_native_check(native-kingdoms-playback-missing-map ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_playback.py"
          --home "${oa_setup_path}-playback-missing-map-home" --missing-map
          -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
      endif()
      if(TEST native-kingdoms-playback-missing-map)
        set_tests_properties(native-kingdoms-playback-missing-map PROPERTIES TIMEOUT 180)
        oa_kingdoms_corpus_tests(native-kingdoms-playback-missing-map)
      endif()
      # The connection screen's Recordings button opens the Library's replays: what they
      # say of a recording, watching one and coming back to it, Watch from, Export, Keep and
      # Delete.
      oa_add_kingdoms_native_check(native-kingdoms-recordings ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_recordings.py"
        --home "${oa_setup_path}-recordings-home" ${oa_kingdoms_window}
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
      if(TEST native-kingdoms-recordings)
        set_tests_properties(native-kingdoms-recordings PROPERTIES TIMEOUT 300)
        oa_kingdoms_corpus_tests(native-kingdoms-recordings)
      endif()
    endif()

    # The commander is still walking here. It reaches its destination at tick 37.
    file(WRITE "${oa_setup_path}-frame-walking.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Abnar's Terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, definition TARNECRO #125, max health 16000
Setup SHA-256: df4b71d10d0db7157c4a24e3c6c70ef93012178690422fdfa7ce8c35c6a56107
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 512x432 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
LIVE slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
Requested match seed: 7
MOVE slot 127 Move_Ground target XYZ 42991616,4063232,199229440
Model slot 127 at 283,191 layers 260,146..323,213 empty shadow projected
FINAL slot 127 ARAKING #14 XYZ 40595387,4063232,199636747 facing 50904 health 16000
FINAL slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
MOVE slot 127 final XYZ 40595387,4063232,199636747 has not reached the goal
SEARCH worked 1 seeds 0 expansions 0
Panel BottomBar at 0,431 size 512x49 state 1
Panel UnitMenu at 512,128 size 128x352 state 0
Battle view: 640x480 at 336,2824 pixels, visible units: 1.
Mixed shroud cells: 63.
Renderer: software (software)
Renderer ladder: software, 0 differing pixels.
Renderer ladder: hardware-2d, 0 differing pixels.
Blend rule: outside it 0 opaque, 0 blended and N mesh pixels of N, 0 on a seam.
Renderer ladder: full-3d, 0 pixels outside the blend rule.
Ticks run: 21 of 21.
]==])
    oa_skirmish_frame_check("Abnar's Terrace" walking 21
      c3495c6a55d828fd04e162c4f384382ea25c92fe88f190cd968e743da2969c72
      bc2f912f8c40a2588fa8b2f2708c946fb82aa6ab5736e9ebfb995d669c555f5e
      walking --give-orders --input-events "${oa_setup_path}-pointer.json")

    # Compare the player's view and the builder's view of the same tick.
    file(WRITE "${oa_setup_path}-castle.json" [=[{"view_unit":285,"steps":[]}]=])
    # The local monarch raises a tower beside the start. The camera sits on
    # that tower while its build remaining is still above zero.
    file(WRITE "${oa_setup_path}-abnar-tower.json"
      [=[{"view_unit":131,"steps":[],"moves":[{"tick":1,"slot":127,"x":41,"z":186,"build":"ARAAT"}]}]=])
    set(oa_castle_trace f7e609845f7aba7d35d4792de6279cc7291ada904e78794bdb55e74ad68aada5)
    set(oa_castle_digest 845b0d39837a650a809d1ecc8b05f85f232d0d20f8a745a6b8c4436a7a859b03)
    set(oa_castle_start
      "Tick 100: state 0b808193, units 2, players 2, projectiles 0\n"
      "Tick 200: state c865d6e0, units 2, players 2, projectiles 0\n"
      "Tick 300: state 2c982b09, units 2, players 2, projectiles 0\n"
      "Tick 400: state 6091d07f, units 2, players 2, projectiles 0\n"
      "Tick 500: state 17a18c82, units 2, players 2, projectiles 0\n")
    set(oa_player_units
      "Model slot 127 at 256,185 layers 236,149..275,204 empty shadow projected\n"
      "FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
      "FINAL slot 244 TARNECRO #59 XYZ 230685727,4128768,33030145 facing 65516 health 16000\n")
    set(oa_player_end "Mixed shroud cells: 46.\n" ${oa_frame_ladder} "Ticks run: 594 of 594.\n")
    file(WRITE "${oa_setup_path}-frame-stationary.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Abnar's Terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, definition TARNECRO #125, max health 16000
Setup SHA-256: df4b71d10d0db7157c4a24e3c6c70ef93012178690422fdfa7ce8c35c6a56107
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 512x432 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
LIVE slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
Requested match seed: 7
Tick 100: state cb11fe85, units 2, players 2, projectiles 0
Tick 200: state e84a62bc, units 3, players 2, projectiles 0
Tick 300: state 4257c4cc, units 3, players 2, projectiles 0
Tick 400: state 924ff7be, units 4, players 2, projectiles 0
Tick 500: state 5ba5cf34, units 3, players 2, projectiles 0
Model slot 127 at 256,185 layers 236,149..275,204 empty shadow projected
FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
FINAL slot 231 TARCASTL #40 XYZ 209715200,4063232,30408704 facing 34090 health 3007
FINAL slot 244 TARNECRO #59 XYZ 215439065,4063232,34598446 facing 9793 health 16000
SEARCH worked 2 seeds 2 expansions 77
Panel BottomBar at 0,431 size 512x49 state 1
Panel UnitMenu at 512,128 size 128x352 state 0
Battle view: 640x480 at 336,2824 pixels, visible units: 1.
Mixed shroud cells: 46.
Renderer: software (software)
Renderer ladder: software, 0 differing pixels.
Renderer ladder: hardware-2d, 0 differing pixels.
Blend rule: outside it 0 opaque, 0 blended and N mesh pixels of N, 0 on a seam.
Renderer ladder: full-3d, 0 pixels outside the blend rule.
Ticks run: 594 of 594.
]==])
    oa_skirmish_frame_check("Abnar's Terrace" stationary 594
      92754632b7b33941ed22197b13c4cfd0409870bd8e51768ef639bdd26739df59
      ${oa_castle_trace}
      stationary --input-events "${oa_setup_path}-pointer.json")
    file(WRITE "${oa_setup_path}-selected.json" [=[{"show_damage":true,"select_visible":true,"steps":[]}]=])
    set(oa_selected_panels "${oa_panel_positions}1\n"
      "Build menu: ARAWALL ARANGATE ARALODE ARAAT ARATRANS ARAKEEP ARAGOD\n" ${oa_player_view})
    file(WRITE "${oa_setup_path}-frame-selected.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Abnar's Terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, definition TARNECRO #125, max health 16000
Setup SHA-256: df4b71d10d0db7157c4a24e3c6c70ef93012178690422fdfa7ce8c35c6a56107
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 512x432 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
LIVE slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
Requested match seed: 7
Tick 100: state cb11fe85, units 2, players 2, projectiles 0
Tick 200: state e84a62bc, units 3, players 2, projectiles 0
Tick 300: state 4257c4cc, units 3, players 2, projectiles 0
Tick 400: state 924ff7be, units 4, players 2, projectiles 0
Tick 500: state 5ba5cf34, units 3, players 2, projectiles 0
Selected local units: 1.
Model slot 127 at 256,185 layers 236,149..275,204 empty shadow projected
FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
FINAL slot 231 TARCASTL #40 XYZ 209715200,4063232,30408704 facing 34090 health 3007
FINAL slot 244 TARNECRO #59 XYZ 215439065,4063232,34598446 facing 9793 health 16000
SEARCH worked 2 seeds 2 expansions 77
Panel BottomBar at 0,431 size 512x49 state 1
Panel UnitMenu at 512,128 size 128x352 state 1
Build menu: ARAWALL ARANGATE ARALODE ARAAT ARATRANS ARAKEEP ARAGOD
Battle view: 640x480 at 336,2824 pixels, visible units: 1.
Mixed shroud cells: 46.
Renderer: software (software)
Renderer ladder: software, 0 differing pixels.
Renderer ladder: hardware-2d, 0 differing pixels.
Blend rule: outside it 0 opaque, 0 blended and N mesh pixels of N, 0 on a seam.
Renderer ladder: full-3d, 0 pixels outside the blend rule.
Ticks run: 594 of 594.
]==])
    oa_skirmish_frame_check("Abnar's Terrace" selected 594
      6919a9fb044c47799e3f85bdb9f27bd8d7acf6d48077cae67a536d81e0be5a25
      ${oa_castle_trace} selected --input-events "${oa_setup_path}-selected.json")
    set(oa_tower_trace 4e290d11665c0193d72933f5bf64fde892241fbb11487b481c872b707ac3fd6a)
    set(oa_tower_digest bc5cb1c97ae131b664091c134323cd7513f5b0bbea01eb9d596e8f6664c6dde1)
    file(WRITE "${oa_setup_path}-frame-construction.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Abnar's Terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, definition TARNECRO #125, max health 16000
Setup SHA-256: df4b71d10d0db7157c4a24e3c6c70ef93012178690422fdfa7ce8c35c6a56107
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 512x432 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
LIVE slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
Requested match seed: 7
Order after tick 1: BUILD ARAAT slot 127 MobileBuild target XYZ 42991616,4063232,195035136
Tick 100: state 3c381b85, units 3, players 2, projectiles 0
Tick 200: state 7d5b9abd, units 4, players 2, projectiles 0
Tick 300: state 9210da08, units 4, players 2, projectiles 0
Tick 400: state b24e4391, units 4, players 2, projectiles 0
Viewing seat 0, slot 131, build remaining 0.588897.
Model slot 131 at 256,216 layers 230,147..282,242 empty shadow projected
Model slot 127 at 211,263 layers 184,206..237,289 empty shadow projected
FINAL slot 127 ARAKING #14 XYZ 40581618,4063232,198698781 facing 57696 health 16000
FINAL slot 131 ARAAT #2 XYZ 43515904,4063232,195559424 facing 32768 health 1932
FINAL slot 244 TARNECRO #59 XYZ 232822252,4194304,32503167 facing 49643 health 16000
FINAL slot 272 tarlode #54 XYZ 232783872,4194304,30408704 facing 32768 health 5680
SEARCH worked 3 seeds 2 expansions 66
Panel BottomBar at 0,431 size 512x49 state 1
Panel UnitMenu at 512,128 size 128x352 state 0
Battle view: 640x480 at 408,2737 pixels, visible units: 2.
Mixed shroud cells: 50.
Renderer: software (software)
Renderer ladder: software, 0 differing pixels.
Renderer ladder: hardware-2d, 0 differing pixels.
Blend rule: outside it 0 opaque, 0 blended and N mesh pixels of N, 0 on a seam.
Renderer ladder: full-3d, 0 pixels outside the blend rule.
Ticks run: 400 of 400.
]==])
    oa_skirmish_frame_check("Abnar's Terrace" construction 400
      ${oa_tower_digest}
      ${oa_tower_trace}
      construction --input-events "${oa_setup_path}-abnar-tower.json")

    # Isolate the selection ring and builder panel from health plates.
    file(WRITE "${oa_setup_path}-builder.json" [=[{"select_visible":true,"steps":[]}]=])
    oa_skirmish_frame_check("Abnar's Terrace" builder 594
      766aae826405272e34ac83182d5cccb8645763124da7911e3e41e348b90d04aa
      ${oa_castle_trace} selected --input-events "${oa_setup_path}-builder.json")
    file(WRITE "${oa_setup_path}-health.json"
      [=[{"view_unit":131,"show_damage":true,"steps":[],"moves":[{"tick":1,"slot":127,"x":41,"z":186,"build":"ARAAT"}]}]=])
    oa_skirmish_frame_check("Abnar's Terrace" health 400
      8f8d1211f03b59b5738e2f34c133262d31f8d2aa816477d252ad314cec2b4658
      ${oa_tower_trace} construction --input-events "${oa_setup_path}-health.json")

    file(WRITE "${oa_setup_path}-frame-complete.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Abnar's Terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, definition TARNECRO #125, max health 16000
Setup SHA-256: df4b71d10d0db7157c4a24e3c6c70ef93012178690422fdfa7ce8c35c6a56107
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 512x432 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
LIVE slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
Requested match seed: 7
Order after tick 1: BUILD ARAAT slot 127 MobileBuild target XYZ 42991616,4063232,195035136
Tick 100: state 3c381b85, units 3, players 2, projectiles 0
Tick 200: state 7d5b9abd, units 4, players 2, projectiles 0
Tick 300: state 9210da08, units 4, players 2, projectiles 0
Tick 400: state b24e4391, units 4, players 2, projectiles 0
Tick 500: state 00e15cb3, units 5, players 2, projectiles 0
Tick 600: state c3b8cf8e, units 5, players 2, projectiles 0
Tick 700: state 3bc96546, units 5, players 2, projectiles 0
Tick 800: state 280f336c, units 5, players 2, projectiles 0
Tick 900: state 1671ce71, units 5, players 2, projectiles 0
Tick 1000: state bf114480, units 5, players 2, projectiles 0
Tick 1100: state ecdf8e88, units 5, players 2, projectiles 0
Viewing seat 0, slot 131, build remaining 0.
Model slot 131 at 256,216 layers 230,147..282,242 240,144..272,196 shadow projected
Model slot 127 at 211,263 layers 184,212..253,289 empty shadow projected
FINAL slot 127 ARAKING #14 XYZ 40581618,4063232,198698781 facing 57696 health 16000
FINAL slot 131 ARAAT #2 XYZ 43515904,4063232,195559424 facing 32768 health 4700
FINAL slot 244 TARNECRO #59 XYZ 233277122,4194304,27756226 facing 3876 health 16000
FINAL slot 259 TARCASTL #40 XYZ 228589568,4194304,15728640 facing 35888 health 6813
FINAL slot 272 tarlode #54 XYZ 232783872,4194304,30408704 facing 32768 health 5680
SEARCH worked 3 seeds 2 expansions 66
Panel BottomBar at 0,431 size 512x49 state 1
Panel UnitMenu at 512,128 size 128x352 state 0
Battle view: 640x480 at 408,2737 pixels, visible units: 2.
Mixed shroud cells: 43.
Ticks run: 1100 of 1100.
]==])
    oa_skirmish_frame_check("Abnar's Terrace" complete 1100
      17efacf26397e494778856718668fe7246f609c18455c7d850b98afe72b8a0ce
      c9d531a7267ae084bcfd985fedc3ab7b1d35398442bbc2ce270495a6583ba581
      complete --input-events "${oa_setup_path}-abnar-tower.json")

    # The local monarch raises a barracks. That barracks trains a swordsman,
    # and the camera sits on the swordsman once the factory has finished it.
    file(WRITE "${oa_setup_path}-product.json"
      [=[{"random_start_locations":false,"steps":[],"view_unit":61,"moves":[{"tick":1,"slot":54,"x":33,"z":190,"build":"ARAKEEP"},{"tick":2000,"slot":22,"x":37,"z":190,"build":"ARASWORD"}]}]=])
    file(WRITE "${oa_setup_path}-frame-product.txt" [=[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Abnar's Terrace, 288x224 cells
StartPos1: 37,190 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 31 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, definition TARNECRO #125, max health 16000
Setup SHA-256: 22498e86fdf3800132719a497ddb4b8feb5d3b7aee1ca580794e93f6e8ec02dc
Start 1 ground height: 62
Start 2 ground height: 62
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 512x432 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 208 sections, 64512 plots, 16128 sight words.
Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 54 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000
LIVE slot 277 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000
Requested match seed: 7
Order after tick 1: BUILD ARAKEEP slot 54 MobileBuild target XYZ 34603008,4063232,199229440
Tick 100: state 9ed6d84a, units 3, players 2, projectiles 0
Tick 200: state 52e98fc0, units 4, players 2, projectiles 0
Tick 300: state feb909de, units 4, players 2, projectiles 0
Tick 400: state ff48784c, units 4, players 2, projectiles 0
Tick 500: state f5d3d251, units 4, players 2, projectiles 0
Tick 600: state 402a782c, units 4, players 2, projectiles 0
Tick 700: state 71e014ad, units 5, players 2, projectiles 0
Tick 800: state 45c9cbb9, units 5, players 2, projectiles 0
Tick 900: state 579f9c0d, units 5, players 2, projectiles 0
Tick 1000: state 965c5e74, units 5, players 2, projectiles 0
Tick 1100: state e73960de, units 5, players 2, projectiles 0
Tick 1200: state 7cf8c1a5, units 5, players 2, projectiles 0
Tick 1300: state c6f0b052, units 5, players 2, projectiles 0
Tick 1400: state eeb3a456, units 5, players 2, projectiles 0
Tick 1500: state 7cf39f95, units 5, players 2, projectiles 0
Tick 1600: state e189dab7, units 5, players 2, projectiles 0
Tick 1700: state 51774578, units 5, players 2, projectiles 0
Tick 1800: state ef421566, units 5, players 2, projectiles 0
Tick 1900: state 3c1a60f6, units 5, players 2, projectiles 0
Tick 2000: state f425d858, units 5, players 2, projectiles 0
Order after tick 2000: BUILD ARASWORD slot 22 BuildingBuild
Tick 2100: state 2bbf7c40, units 6, players 2, projectiles 0
Tick 2200: state a2253ec6, units 7, players 2, projectiles 0
Tick 2300: state 57894f66, units 7, players 2, projectiles 0
Factory slot 22 completed slot 61.
Tick 2400: state 33bc063e, units 7, players 2, projectiles 0
Viewing seat 0, slot 61, build remaining 0.
Model slot 22 at 309,118 layers 235,-7..382,194 269,-6..409,222 shadow projected
Model slot 54 at 373,123 layers 332,69..394,144 empty shadow projected
Model slot 61 at 256,216 layers 227,182..274,234 empty shadow animated
FINAL slot 22 ARAKEEP #13 XYZ 35127296,4063232,199229440 facing 30822 health 17162
FINAL slot 54 ARAKING #14 XYZ 39375884,4063232,199614571 facing 15441 health 16000
FINAL slot 61 ARASWORD #28 XYZ 31691239,4063232,205699368 facing 18408 health 2500
FINAL slot 152 tarlode #54 XYZ 232783872,4194304,30408704 facing 32768 health 5680
FINAL slot 211 TARCASTL #40 XYZ 210763776,4063232,59768832 facing 31182 health 16558
FINAL slot 277 TARNECRO #59 XYZ 233785911,4194304,32376827 facing 55971 health 16000
FINAL slot 294 TARBLACK #37 XYZ 210772784,4063232,68145019 facing 32768 health 608
SEARCH worked 5 seeds 5 expansions 121
]=]
      "${oa_panel_positions}0\n"
      "Battle view: 640x480 at 227,2891 pixels, visible units: 3.\n"
      "Mixed shroud cells: 31.\n"
      "Ticks run: 2400 of 2400.\n")
    oa_skirmish_frame_check("Abnar's Terrace" product 2400
      25420e61c899cc2d6fa589d87128588caf01a19fd239f14eee2748fcddc188cf
      27d82276f7ca5b0b0a325725a074e95946285f8f914ddeb134d13dc6a069c435
      product --input-events "${oa_setup_path}-product.json")

    file(WRITE "${oa_setup_path}-drag.json"
      [=[{"steps":[{"frame":1,"events":[{"kind":"button_down","x":202,"y":119,"button":"left"},{"kind":"pointer_move","x":308,"y":236}]}]}]=])
    oa_skirmish_frame_check("Abnar's Terrace" drag 594
      cf7ba5763d8891af8f24155606643c11a8138c9eae1d651840448329153b7a5f
      ${oa_castle_trace} stationary --input-events "${oa_setup_path}-drag.json")

    # Inner Circle uses fixed starts for the combat and construction routes.
    # A turn away from the opposing monarch leaves a clear view of the
    # projectile before it strikes. Both pictures use the same orders.
    # The computer's dungeon stands beside the road north, so earlier
    # shots have already worn the king. A fireball leaves the enemy monarch
    # at tick 3133. It is in the air between the two at tick 3136, with the
    # king at 13617, and strikes him at tick 3141, where he falls to 12671.
    file(WRITE "${oa_setup_path}-flight.json" [=[
{"random_start_locations":false,"steps": [], "view_unit": 54, "moves": [
    {"tick": 1, "slot": 54, "x": 154, "z": 164},
    {"tick": 1280, "slot": 54, "x": 154, "z": 135},
    {"tick": 1610, "slot": 54, "x": 162, "z": 131},
    {"tick": 1770, "slot": 54, "x": 162, "z": 36},
    {"tick": 2810, "slot": 54, "x": 133, "z": 36},
    {"tick": 3050, "slot": 54, "x": 160, "z": 39}
]}
]=])
    set(oa_circle_start
      "Total Annihilation: Kingdoms\n"
      "Archives mounted: 16\n"
      "Terrain: Inner Circle, 192x192 cells\n"
      "StartPos1: 28,164 cells\n"
      "Loading screen: 41% to 75%, movie picture 154 of 234\n"
      "Skirmish setup: 8 sides, 203 unit types, 39 feature types\n"
      "Unit pool: 1501 slots, 150 per seat, one spare\n"
      "Seat 0 (local, ARA), slots 1-150: StartPos1 28,164 cells, raw XZ 29360128,171966464, definition ARAKING #14, max health 16000\n"
      "Seat 1 (computer, TAR), slots 151-300: StartPos2 159,35 cells, raw XZ 166723584,36700160, definition TARNECRO #125, max health 16000\n"
      "Setup SHA-256: 3067d01560e7d15115045ac3041dbbc45187b1e64cc7953e8a7ea20f8c44e3eb\n"
      "Start 1 ground height: 63\n"
      "Start 2 ground height: 63\n"
      "Match types: 70, ARAKING #14, TARNECRO #59\n"
      "Play area: 512x432 pixels.\n"
      "Loading: Player / AI Matt, acknowledgements 1,1, gate 1\n"
      "Terrain loaded: 99 sections, 36864 plots, 9216 sight words.\n"
      "Terrain file: maps/Inner Circle.tnt, 9216 graphic cells, zhon palette, 256 grey entries.\n"
      "Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.\n"
      "Match phase: 3\n"
      "LIVE slot 54 ARAKING #14 XYZ 29360128,4128768,171966464 facing 32768 health 16000\n"
      "LIVE slot 277 TARNECRO #59 XYZ 166723584,4128768,36700160 facing 32768 health 16000\n"
      "Requested match seed: 7\n")
    foreach(route IN ITEMS contact hover)
      oa_add_kingdoms_native_check(native-kingdoms-skirmish-${route} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" --${route}
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
    endforeach()
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-click-orders ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_click_orders.py" "${oa_setup_path}-flight.json"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    if(TEST native-kingdoms-skirmish-click-orders)
      set_tests_properties(native-kingdoms-skirmish-click-orders PROPERTIES TIMEOUT 600)
    endif()
    # The battle's cursor in a window: the animated attack cursor the game
    # draws, frame by frame against its pinned pictures.
    oa_add_kingdoms_native_check(native-kingdoms-hardware-cursor ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_hardware_cursor.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    if(TEST native-kingdoms-hardware-cursor)
      set_tests_properties(native-kingdoms-hardware-cursor PROPERTIES TIMEOUT 600)
    endif()
    foreach(outcome IN ITEMS attack defeat victory)
      oa_add_kingdoms_native_check(native-kingdoms-skirmish-${outcome} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" --${outcome} "${oa_setup_path}-flight.json"
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
    endforeach()
    set(oa_approach ${oa_circle_start}
      "Order after tick 1: MOVE slot 54 Move_Ground target XYZ 161480704,4194304,171966464\n"
      "Tick 100: state 1c45dca0, units 2, players 2, projectiles 0\n"
      "Tick 200: state d32978c0, units 2, players 2, projectiles 0\n"
      "Tick 300: state 9744a2e2, units 2, players 2, projectiles 0\n"
      "Tick 400: state 37cd561a, units 3, players 2, projectiles 0\n"
      "Tick 500: state b3672055, units 3, players 2, projectiles 0\n"
      "Tick 600: state a85908a6, units 3, players 2, projectiles 0\n"
      "Tick 700: state 2ca22779, units 3, players 2, projectiles 0\n"
      "Tick 800: state 99a4317a, units 3, players 2, projectiles 0\n"
      "Tick 900: state b66d51bb, units 4, players 2, projectiles 0\n"
      "Tick 1000: state 9552dc4c, units 4, players 2, projectiles 0\n"
      "Tick 1100: state db6bc4ae, units 4, players 2, projectiles 0\n"
      "Tick 1200: state f2d73b0d, units 4, players 2, projectiles 0\n"
      "Order after tick 1280: MOVE slot 54 Move_Ground target XYZ 161480704,4128768,141557760\n"
      "Tick 1300: state c0a471a8, units 4, players 2, projectiles 0\n"
      "Tick 1400: state ffd10b39, units 4, players 2, projectiles 0\n"
      "Tick 1500: state fb66d967, units 4, players 2, projectiles 0\n"
      "Tick 1600: state 0251634f, units 4, players 2, projectiles 0\n"
      "Order after tick 1610: MOVE slot 54 Move_Ground target XYZ 169869312,4128768,137363456\n"
      "Tick 1700: state 3e50bc00, units 4, players 2, projectiles 0\n"
      "Order after tick 1770: MOVE slot 54 Move_Ground target XYZ 169869312,4128768,37748736\n"
      "Tick 1800: state 80c446d8, units 4, players 2, projectiles 0\n"
      "Tick 1900: state 2604c350, units 4, players 2, projectiles 0\n"
      "Tick 2000: state a34a3ec2, units 4, players 2, projectiles 0\n"
      "Tick 2100: state 38aaef3f, units 4, players 2, projectiles 0\n"
      "Tick 2200: state 2970946f, units 4, players 2, projectiles 0\n"
      "Tick 2300: state 84a42ba2, units 4, players 2, projectiles 0\n"
      "Tick 2400: state 4d6a60e4, units 4, players 2, projectiles 0\n"
      "Tick 2500: state 6b58dffa, units 4, players 2, projectiles 0\n"
      "Tick 2600: state 9794798c, units 4, players 2, projectiles 0\n"
      "Tick 2700: state d42fd110, units 4, players 2, projectiles 0\n"
      "Tick 2800: state 81f220d2, units 4, players 2, projectiles 0\n")
    set(oa_flight_start ${oa_approach}
      "Order after tick 2810: MOVE slot 54 Move_Ground target XYZ 139460608,4128768,37748736\n"
      "Tick 2900: state cd2fc613, units 4, players 2, projectiles 0\n"
      "Tick 3000: state 9466380f, units 4, players 2, projectiles 0\n"
      "Order after tick 3050: MOVE slot 54 Move_Ground target XYZ 167772160,4128768,40894464\n"
      "Tick 3100: state aa133dfa, units 4, players 2, projectiles 0\n"
      "Viewing seat 0, slot 54, build remaining 0.\n")
    file(WRITE "${oa_setup_path}-frame-flight.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Inner Circle, 192x192 cells
StartPos1: 28,164 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 39 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 28,164 cells, raw XZ 29360128,171966464, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 159,35 cells, raw XZ 166723584,36700160, definition TARNECRO #125, max health 16000
Setup SHA-256: 3067d01560e7d15115045ac3041dbbc45187b1e64cc7953e8a7ea20f8c44e3eb
Start 1 ground height: 63
Start 2 ground height: 63
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 512x432 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 99 sections, 36864 plots, 9216 sight words.
Terrain file: maps/Inner Circle.tnt, 9216 graphic cells, zhon palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 54 ARAKING #14 XYZ 29360128,4128768,171966464 facing 32768 health 16000
LIVE slot 277 TARNECRO #59 XYZ 166723584,4128768,36700160 facing 32768 health 16000
Requested match seed: 7
Order after tick 1: MOVE slot 54 Move_Ground target XYZ 161480704,4194304,171966464
Tick 100: state 1c45dca0, units 2, players 2, projectiles 0
Tick 200: state d32978c0, units 2, players 2, projectiles 0
Tick 300: state 9744a2e2, units 2, players 2, projectiles 0
Tick 400: state 37cd561a, units 3, players 2, projectiles 0
Tick 500: state b3672055, units 3, players 2, projectiles 0
Tick 600: state a85908a6, units 3, players 2, projectiles 0
Tick 700: state 2ca22779, units 3, players 2, projectiles 0
Tick 800: state 99a4317a, units 3, players 2, projectiles 0
Tick 900: state b66d51bb, units 4, players 2, projectiles 0
Tick 1000: state 9552dc4c, units 4, players 2, projectiles 0
Tick 1100: state db6bc4ae, units 4, players 2, projectiles 0
Tick 1200: state f2d73b0d, units 4, players 2, projectiles 0
Order after tick 1280: MOVE slot 54 Move_Ground target XYZ 161480704,4128768,141557760
Tick 1300: state c0a471a8, units 4, players 2, projectiles 0
Tick 1400: state ffd10b39, units 4, players 2, projectiles 0
Tick 1500: state fb66d967, units 4, players 2, projectiles 0
Tick 1600: state 0251634f, units 4, players 2, projectiles 0
Order after tick 1610: MOVE slot 54 Move_Ground target XYZ 169869312,4128768,137363456
Tick 1700: state 3e50bc00, units 4, players 2, projectiles 0
Order after tick 1770: MOVE slot 54 Move_Ground target XYZ 169869312,4128768,37748736
Tick 1800: state 80c446d8, units 4, players 2, projectiles 0
Tick 1900: state 2604c350, units 4, players 2, projectiles 0
Tick 2000: state a34a3ec2, units 4, players 2, projectiles 0
Tick 2100: state 38aaef3f, units 4, players 2, projectiles 0
Tick 2200: state 2970946f, units 4, players 2, projectiles 0
Tick 2300: state 84a42ba2, units 4, players 2, projectiles 0
Tick 2400: state 4d6a60e4, units 4, players 2, projectiles 0
Tick 2500: state 6b58dffa, units 4, players 2, projectiles 0
Tick 2600: state 9794798c, units 4, players 2, projectiles 0
Tick 2700: state d42fd110, units 4, players 2, projectiles 0
Tick 2800: state 81f220d2, units 4, players 2, projectiles 0
Order after tick 2810: MOVE slot 54 Move_Ground target XYZ 139460608,4128768,37748736
Tick 2900: state cd2fc613, units 4, players 2, projectiles 0
Tick 3000: state 9466380f, units 4, players 2, projectiles 0
Order after tick 3050: MOVE slot 54 Move_Ground target XYZ 167772160,4128768,40894464
Tick 3100: state aa133dfa, units 4, players 2, projectiles 0
Viewing seat 0, slot 54, build remaining 0.
Model slot 277 at 407,186 layers 373,144..446,212 empty shadow projected
Model slot 54 at 256,216 layers 235,171..297,236 empty shadow projected
Model slot 276 at 448,287 layers 370,207..535,445 empty shadow projected
FINAL slot 54 ARAKING #14 XYZ 157346524,4128768,39421267 facing 48600 health 13617
FINAL slot 264 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680
FINAL slot 276 TARDUNG #44 XYZ 169869312,4063232,44040192 facing 34434 health 1970
FINAL slot 277 TARNECRO #59 XYZ 167227393,4128768,37431050 facing 18870 health 16000
MOVE slot 54 final XYZ 157346524,4128768,39421267 has not reached the goal
SEARCH worked 31 seeds 19 expansions 805
Panel BottomBar at 0,431 size 512x49 state 1
Panel UnitMenu at 512,128 size 128x352 state 0
Battle view: 640x480 at 2144,354 pixels, visible units: 3.
Blood drawn: 0 drops, 9 ground spots.
Mixed shroud cells: 67.
Renderer: software (software)
Renderer ladder: software, 0 differing pixels.
Renderer ladder: hardware-2d, 0 differing pixels.
Blend rule: outside it 0 opaque, 0 blended and N mesh pixels of N, 0 on a seam.
Renderer ladder: full-3d, 0 pixels outside the blend rule.
Ticks run: 3136 of 3136.
]==])
    oa_skirmish_frame_check("Inner Circle" flight 3136
      96bc5c14fefd467fd3b622cfc6e7c3fec18b64d349ea3a7a49fb1fd70ac6d71c
      13a3116c2e4e945b0f875d6b3b520a02f6298473b05bc63d238935501913611a
      flight --input-events "${oa_setup_path}-flight.json")

    file(WRITE "${oa_setup_path}-frame-hit.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Inner Circle, 192x192 cells
StartPos1: 28,164 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 39 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 28,164 cells, raw XZ 29360128,171966464, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 159,35 cells, raw XZ 166723584,36700160, definition TARNECRO #125, max health 16000
Setup SHA-256: 3067d01560e7d15115045ac3041dbbc45187b1e64cc7953e8a7ea20f8c44e3eb
Start 1 ground height: 63
Start 2 ground height: 63
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 512x432 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 99 sections, 36864 plots, 9216 sight words.
Terrain file: maps/Inner Circle.tnt, 9216 graphic cells, zhon palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 54 ARAKING #14 XYZ 29360128,4128768,171966464 facing 32768 health 16000
LIVE slot 277 TARNECRO #59 XYZ 166723584,4128768,36700160 facing 32768 health 16000
Requested match seed: 7
Order after tick 1: MOVE slot 54 Move_Ground target XYZ 161480704,4194304,171966464
Tick 100: state 1c45dca0, units 2, players 2, projectiles 0
Tick 200: state d32978c0, units 2, players 2, projectiles 0
Tick 300: state 9744a2e2, units 2, players 2, projectiles 0
Tick 400: state 37cd561a, units 3, players 2, projectiles 0
Tick 500: state b3672055, units 3, players 2, projectiles 0
Tick 600: state a85908a6, units 3, players 2, projectiles 0
Tick 700: state 2ca22779, units 3, players 2, projectiles 0
Tick 800: state 99a4317a, units 3, players 2, projectiles 0
Tick 900: state b66d51bb, units 4, players 2, projectiles 0
Tick 1000: state 9552dc4c, units 4, players 2, projectiles 0
Tick 1100: state db6bc4ae, units 4, players 2, projectiles 0
Tick 1200: state f2d73b0d, units 4, players 2, projectiles 0
Order after tick 1280: MOVE slot 54 Move_Ground target XYZ 161480704,4128768,141557760
Tick 1300: state c0a471a8, units 4, players 2, projectiles 0
Tick 1400: state ffd10b39, units 4, players 2, projectiles 0
Tick 1500: state fb66d967, units 4, players 2, projectiles 0
Tick 1600: state 0251634f, units 4, players 2, projectiles 0
Order after tick 1610: MOVE slot 54 Move_Ground target XYZ 169869312,4128768,137363456
Tick 1700: state 3e50bc00, units 4, players 2, projectiles 0
Order after tick 1770: MOVE slot 54 Move_Ground target XYZ 169869312,4128768,37748736
Tick 1800: state 80c446d8, units 4, players 2, projectiles 0
Tick 1900: state 2604c350, units 4, players 2, projectiles 0
Tick 2000: state a34a3ec2, units 4, players 2, projectiles 0
Tick 2100: state 38aaef3f, units 4, players 2, projectiles 0
Tick 2200: state 2970946f, units 4, players 2, projectiles 0
Tick 2300: state 84a42ba2, units 4, players 2, projectiles 0
Tick 2400: state 4d6a60e4, units 4, players 2, projectiles 0
Tick 2500: state 6b58dffa, units 4, players 2, projectiles 0
Tick 2600: state 9794798c, units 4, players 2, projectiles 0
Tick 2700: state d42fd110, units 4, players 2, projectiles 0
Tick 2800: state 81f220d2, units 4, players 2, projectiles 0
Order after tick 2810: MOVE slot 54 Move_Ground target XYZ 139460608,4128768,37748736
Tick 2900: state cd2fc613, units 4, players 2, projectiles 0
Tick 3000: state 9466380f, units 4, players 2, projectiles 0
Order after tick 3050: MOVE slot 54 Move_Ground target XYZ 167772160,4128768,40894464
Tick 3100: state aa133dfa, units 4, players 2, projectiles 0
Viewing seat 0, slot 54, build remaining 0.
Model slot 277 at 399,186 layers 350,149..436,213 empty shadow projected
Model slot 54 at 256,217 layers 235,172..294,237 empty shadow projected
Model slot 276 at 440,287 layers 362,207..527,445 empty shadow projected
FINAL slot 54 ARAKING #14 XYZ 157868634,4128768,39453322 facing 48589 health 12671
FINAL slot 264 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680
FINAL slot 276 TARDUNG #44 XYZ 169869312,4063232,44040192 facing 34434 health 1929
FINAL slot 277 TARNECRO #59 XYZ 167227393,4128768,37431050 facing 19040 health 16000
MOVE slot 54 final XYZ 157868634,4128768,39453322 has not reached the goal
SEARCH worked 31 seeds 19 expansions 805
Panel BottomBar at 0,431 size 512x49 state 1
Panel UnitMenu at 512,128 size 128x352 state 0
Battle view: 640x480 at 2152,354 pixels, visible units: 3.
Blood drawn: 5 drops, 9 ground spots.
Mixed shroud cells: 67.
Renderer: software (software)
Renderer ladder: software, 0 differing pixels.
Renderer ladder: hardware-2d, 0 differing pixels.
Blend rule: outside it 0 opaque, 0 blended and N mesh pixels of N, 0 on a seam.
Renderer ladder: full-3d, 0 pixels outside the blend rule.
Ticks run: 3141 of 3141.
]==])
    oa_skirmish_frame_check("Inner Circle" hit 3141
      b5064f154f8c96d22384bb07f181f55f60c883d9ed361a563a0f952ca7e5ea56
      26369156c191865f17f0ed065fa5020b7a8dc4d19bc3eef7b1986cd0163ea083
      hit --input-events "${oa_setup_path}-flight.json")

    file(WRITE "${oa_setup_path}-wall.json" [=[{"random_start_locations":false,"steps": [], "moves": [{"tick": 1, "x": 34, "z": 164, "slot": 54, "build": "ARAWALL"}], "view_unit": 54}]=])
    file(WRITE "${oa_setup_path}-frame-wall.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Inner Circle, 192x192 cells
StartPos1: 28,164 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 39 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 28,164 cells, raw XZ 29360128,171966464, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 159,35 cells, raw XZ 166723584,36700160, definition TARNECRO #125, max health 16000
Setup SHA-256: 3067d01560e7d15115045ac3041dbbc45187b1e64cc7953e8a7ea20f8c44e3eb
Start 1 ground height: 63
Start 2 ground height: 63
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 512x432 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 99 sections, 36864 plots, 9216 sight words.
Terrain file: maps/Inner Circle.tnt, 9216 graphic cells, zhon palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 54 ARAKING #14 XYZ 29360128,4128768,171966464 facing 32768 health 16000
LIVE slot 277 TARNECRO #59 XYZ 166723584,4128768,36700160 facing 32768 health 16000
Requested match seed: 7
Order after tick 1: BUILD ARAWALL slot 54 MobileBuild target XYZ 35651584,4128768,171966464
Tick 100: state ba2c0ddf, units 3, players 2, projectiles 0
Tick 200: state 0917c2c8, units 3, players 2, projectiles 0
Viewing seat 0, slot 54, build remaining 0.
Feature model 4 at 295,216 layers 276,168..313,234 empty shadow projected
Model slot 54 at 256,217 layers 231,170..279,237 empty shadow projected
FINAL slot 54 ARAKING #14 XYZ 33117816,4128768,172041504 facing 49461 health 16000
FINAL slot 277 TARNECRO #59 XYZ 145507340,4128768,36716202 facing 16352 health 16000
SEARCH worked 3 seeds 0 expansions 0
Panel BottomBar at 0,431 size 512x49 state 1
Panel UnitMenu at 512,128 size 128x352 state 0
Battle view: 640x480 at 249,2377 pixels, visible units: 1.
Mixed shroud cells: 60.
Ticks run: 240 of 240.
]==])
    oa_skirmish_frame_check("Inner Circle" wall 240
      b5080730c4108e96c0b590afb63eb5927ff1ca298ff594a83d466ac3963e0785
      df28e1bd1798028fe410b3894dc8ec6692d35da8984b38e3dbbfb52c8b90c3f3
      wall --input-events "${oa_setup_path}-wall.json")

    file(WRITE "${oa_setup_path}-tower.json" [=[{"random_start_locations":false,"steps": [], "moves": [{"tick": 1, "x": 34, "z": 164, "slot": 54, "build": "ARAAT"}], "view_unit": 54}]=])
    file(WRITE "${oa_setup_path}-frame-tower.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Inner Circle, 192x192 cells
StartPos1: 28,164 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 39 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 28,164 cells, raw XZ 29360128,171966464, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 159,35 cells, raw XZ 166723584,36700160, definition TARNECRO #125, max health 16000
Setup SHA-256: 3067d01560e7d15115045ac3041dbbc45187b1e64cc7953e8a7ea20f8c44e3eb
Start 1 ground height: 63
Start 2 ground height: 63
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 512x432 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 99 sections, 36864 plots, 9216 sight words.
Terrain file: maps/Inner Circle.tnt, 9216 graphic cells, zhon palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 54 ARAKING #14 XYZ 29360128,4128768,171966464 facing 32768 health 16000
LIVE slot 277 TARNECRO #59 XYZ 166723584,4128768,36700160 facing 32768 health 16000
Requested match seed: 7
Order after tick 1: BUILD ARAAT slot 54 MobileBuild target XYZ 35651584,4128768,171966464
Tick 100: state 1fd99f0a, units 3, players 2, projectiles 0
Tick 200: state 091062a7, units 3, players 2, projectiles 0
Tick 300: state 7a6c302f, units 3, players 2, projectiles 0
Tick 400: state 0656dec2, units 4, players 2, projectiles 0
Tick 500: state 4f34b9b7, units 4, players 2, projectiles 0
Tick 600: state ad5a6763, units 4, players 2, projectiles 0
Tick 700: state 2ead3285, units 4, players 2, projectiles 0
Tick 800: state 05ab8a9a, units 4, players 2, projectiles 0
Tick 900: state 4db6c49c, units 5, players 2, projectiles 0
Viewing seat 0, slot 54, build remaining 0.
Model slot 22 at 303,224 layers 277,155..329,250 empty shadow projected
Model slot 54 at 256,217 layers 227,172..278,238 empty shadow projected
FINAL slot 22 ARAAT #2 XYZ 36175872,4128768,172490752 facing 32768 health 4464
FINAL slot 54 ARAKING #14 XYZ 33117816,4128768,172041504 facing 47631 health 16000
FINAL slot 264 TARHELL #50 XYZ 171966464,4128768,41943040 facing 33386 health 5
FINAL slot 277 TARNECRO #59 XYZ 165202117,4128768,36705107 facing 42279 health 16000
FINAL slot 299 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680
SEARCH worked 6 seeds 2 expansions 34
Panel BottomBar at 0,431 size 512x49 state 1
Panel UnitMenu at 512,128 size 128x352 state 0
Battle view: 640x480 at 249,2377 pixels, visible units: 2.
Mixed shroud cells: 60.
Ticks run: 900 of 900.
]==])
    oa_skirmish_frame_check("Inner Circle" tower 900
      0e33f4bc93a080158a168180553d2d958ad45a01dd893eb79489edbf876e737e
      74ce2516b9ab31a9d239b2a2b5ee17942ce102d6d2fd634d7b8a71c5f1dc3061
      tower --input-events "${oa_setup_path}-tower.json")

    file(WRITE "${oa_setup_path}-destruct.json" [=[{"random_start_locations":false,"steps":[],"moves":[{"tick":1,"slot":54,"x":34,"z":164,"build":"ARAAT"},{"tick":1200,"slot":22,"self_destruct":true}],"view_unit":54}]=])
    file(WRITE "${oa_setup_path}-frame-destruct.txt" [==[
Total Annihilation: Kingdoms
Archives mounted: 16
Terrain: Inner Circle, 192x192 cells
StartPos1: 28,164 cells
Loading screen: 41% to 75%, movie picture 154 of 234
Skirmish setup: 8 sides, 203 unit types, 39 feature types
Unit pool: 1501 slots, 150 per seat, one spare
Seat 0 (local, ARA), slots 1-150: StartPos1 28,164 cells, raw XZ 29360128,171966464, definition ARAKING #14, max health 16000
Seat 1 (computer, TAR), slots 151-300: StartPos2 159,35 cells, raw XZ 166723584,36700160, definition TARNECRO #125, max health 16000
Setup SHA-256: 3067d01560e7d15115045ac3041dbbc45187b1e64cc7953e8a7ea20f8c44e3eb
Start 1 ground height: 63
Start 2 ground height: 63
Match types: 70, ARAKING #14, TARNECRO #59
Play area: 512x432 pixels.
Loading: Player / AI Matt, acknowledgements 1,1, gate 1
Terrain loaded: 99 sections, 36864 plots, 9216 sight words.
Terrain file: maps/Inner Circle.tnt, 9216 graphic cells, zhon palette, 256 grey entries.
Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.
Match phase: 3
LIVE slot 54 ARAKING #14 XYZ 29360128,4128768,171966464 facing 32768 health 16000
LIVE slot 277 TARNECRO #59 XYZ 166723584,4128768,36700160 facing 32768 health 16000
Requested match seed: 7
Order after tick 1: BUILD ARAAT slot 54 MobileBuild target XYZ 35651584,4128768,171966464
Tick 100: state 1fd99f0a, units 3, players 2, projectiles 0
Tick 200: state 091062a7, units 3, players 2, projectiles 0
Tick 300: state 7a6c302f, units 3, players 2, projectiles 0
Tick 400: state 0656dec2, units 4, players 2, projectiles 0
Tick 500: state 4f34b9b7, units 4, players 2, projectiles 0
Tick 600: state ad5a6763, units 4, players 2, projectiles 0
Tick 700: state 2ead3285, units 4, players 2, projectiles 0
Tick 800: state 05ab8a9a, units 4, players 2, projectiles 0
Tick 900: state 4db6c49c, units 5, players 2, projectiles 0
Tick 1000: state 099c1dfc, units 5, players 2, projectiles 0
Tick 1100: state e6fac07b, units 5, players 2, projectiles 0
Tick 1200: state f04eb9a5, units 5, players 2, projectiles 0
Order after tick 1200: SelfDestruct slot 22
Tick 1300: state 1144c2fb, units 4, players 2, projectiles 0
Tick 1400: state 8c47c54e, units 4, players 2, projectiles 0
Viewing seat 0, slot 54, build remaining 0.
Model slot 54 at 256,217 layers 234,172..295,238 empty shadow projected
FINAL slot 54 ARAKING #14 XYZ 33117816,4128768,172041504 facing 47631 health 16000
FINAL slot 264 TARHELL #50 XYZ 171966464,4128768,41943040 facing 33386 health 3090
FINAL slot 277 TARNECRO #59 XYZ 165202117,4128768,36705107 facing 42279 health 16000
FINAL slot 299 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680
SEARCH worked 6 seeds 2 expansions 34
Panel BottomBar at 0,431 size 512x49 state 1
Panel UnitMenu at 512,128 size 128x352 state 0
Battle view: 640x480 at 249,2377 pixels, visible units: 1.
Mixed shroud cells: 74.
Renderer: software (software)
Renderer ladder: software, 0 differing pixels.
Renderer ladder: hardware-2d, 0 differing pixels.
Blend rule: outside it 0 opaque, 0 blended and N mesh pixels of N, 0 on a seam.
Renderer ladder: full-3d, 0 pixels outside the blend rule.
Ticks run: 1470 of 1470.
]==])
    oa_skirmish_frame_check("Inner Circle" destruct 1470
      44c5d00b81cf1b31b5dbf3cf695b2f9470f8e665a678d040a1638924c13ed5db
      305839eec18eb6d864e3a2d84902299f26bd5488797ab65ce252d66873eb3bcd
      destruct --input-events "${oa_setup_path}-destruct.json")

    file(WRITE "${oa_setup_path}-fire.json" [=[
{"random_start_locations":false,"steps": [], "view_unit": 54, "moves": [
    {"tick": 1, "slot": 54, "x": 154, "z": 164},
    {"tick": 1280, "slot": 54, "x": 154, "z": 135},
    {"tick": 1610, "slot": 54, "x": 162, "z": 131},
    {"tick": 1770, "slot": 54, "x": 162, "z": 36},
    {"tick": 2810, "slot": 54, "x": 151, "z": 36},
    {"tick": 2960, "x": 141, "z": 36, "slot": 54, "build": "ARANGATE"}
]}
]=])
    # The shot is in flight at tick 3700, while the king still lives. The
    # gate ordered at tick 2960 is started at tick 2994 and destroyed by
    # tick 3379.
    file(WRITE "${oa_setup_path}-frame-fire.txt" ${oa_approach}
      "Order after tick 2810: MOVE slot 54 Move_Ground target XYZ 158334976,4128768,37748736\n"
      "Tick 2900: state cd2fc613, units 4, players 2, projectiles 0\n"
      "Order after tick 2960: BUILD ARANGATE slot 54 MobileBuild target XYZ 147849216,4128768,37748736\n"
      "Tick 3000: state 512f688f, units 5, players 2, projectiles 0\n"
      "Tick 3100: state ef465554, units 5, players 2, projectiles 0\n"
      "Tick 3200: state beb67007, units 5, players 2, projectiles 0\n"
      "Tick 3300: state 7ac14332, units 5, players 2, projectiles 0\n"
      "Tick 3400: state f493e9fd, units 4, players 2, projectiles 0\n"
      "Tick 3500: state dcfb7eb9, units 4, players 2, projectiles 0\n"
      "Tick 3600: state 85999a30, units 4, players 2, projectiles 1\n"
      "Tick 3700: state 31e03c7d, units 4, players 2, projectiles 1\n"
      "Viewing seat 0, slot 54, build remaining 0.\n"
      "Model slot 54 at 256,216 layers 236,170..275,235 empty shadow projected\n"
      "Model slot 277 at 416,212 layers 377,169..448,236 empty shadow projected\n"
      "Model slot 130 at 121,217 layers 7,138..234,251 11,138..263,152 shadow projected\n"
      "FINAL slot 54 ARAKING #14 XYZ 156701449,4128768,37738083 facing 49385 health 7676\n"
      "FINAL slot 130 ARANGATE #18 XYZ 147849216,4128768,37748736 facing 32768 health 15522\n"
      "FINAL slot 264 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680\n"
      "FINAL slot 277 TARNECRO #59 XYZ 167227393,4128768,37431050 facing 16705 health 13399\n"
      "SEARCH worked 30 seeds 18 expansions 550\n"
      "${oa_panel_positions}0\n"
      "Battle view: 640x480 at 2135,328 pixels, visible units: 3.\n"
      "Blood drawn: 4 drops, 80 ground spots.\n"
      "Mixed shroud cells: 32.\n"
      "Ticks run: 3700 of 3700.\n")
    oa_skirmish_frame_check("Inner Circle" fire 3700
      9d28a43833b219c562a9d64a0b4a5e6556707cae917d7ab0cbea4346c86398a5
      cc4edd4382cc64d35538a9e6a8b543e7f389ac5e87f6201042c1157d4d87da2c
      fire --input-events "${oa_setup_path}-fire.json")

    # The monarch raises a gate south of the computer's start and walks back
    # the way he came, out of the fight. The enemy monarch then shoots the
    # gate until it falls, at tick 6439. The gate is slot 74. The camera
    # sits on the gate while a shot is in flight and again while it still
    # stands, burning. A later view, from the enemy monarch as he walks north
    # past the site at tick 6550, is the wreck where the gate stood.
    file(WRITE "${oa_setup_path}-gate.json" [=[
{"random_start_locations":false,"steps": [], "view_unit": 74, "moves": [
    {"tick": 1, "slot": 54, "x": 154, "z": 164},
    {"tick": 1280, "slot": 54, "x": 154, "z": 135},
    {"tick": 1610, "slot": 54, "x": 162, "z": 131},
    {"tick": 1770, "slot": 54, "x": 162, "z": 36},
    {"tick": 3200, "slot": 54, "x": 161, "z": 55, "build": "ARANGATE"},
    {"tick": 4200, "slot": 54, "x": 154, "z": 131}
]}
]=])
    set(oa_gate_stand ${oa_approach}
      "Tick 2900: state 2faf07b1, units 4, players 2, projectiles 0\n"
      "Tick 3000: state 5fad8ec5, units 3, players 2, projectiles 0\n"
      "Tick 3100: state fa5af428, units 3, players 2, projectiles 0\n"
      "Tick 3200: state 46e0e6ab, units 3, players 2, projectiles 0\n"
      "Order after tick 3200: BUILD ARANGATE slot 54 MobileBuild target XYZ 168820736,4063232,57671680\n"
      "Tick 3300: state fa267ba8, units 3, players 2, projectiles 0\n"
      "Tick 3400: state b03e212d, units 4, players 2, projectiles 0\n"
      "Tick 3500: state 23774d25, units 4, players 2, projectiles 1\n"
      "Tick 3600: state d2ae6c8c, units 4, players 2, projectiles 0\n"
      "Tick 3700: state 6d4a9dde, units 4, players 2, projectiles 1\n"
      "Tick 3800: state 20c0eefc, units 4, players 2, projectiles 1\n"
      "Tick 3900: state 85e22007, units 4, players 2, projectiles 0\n"
      "Tick 4000: state 12fd2663, units 4, players 2, projectiles 0\n"
      "Tick 4100: state 4ea14531, units 4, players 2, projectiles 1\n"
      "Tick 4200: state e09ef4e7, units 4, players 2, projectiles 0\n"
      "Order after tick 4200: MOVE slot 54 Move_Ground target XYZ 161480704,4128768,137363456\n"
      "Tick 4300: state dd3e853e, units 4, players 2, projectiles 0\n"
      "Tick 4400: state b5a870f7, units 4, players 2, projectiles 0\n"
      "Tick 4500: state 8a148ba8, units 4, players 2, projectiles 0\n"
      "Tick 4600: state 7e681870, units 4, players 2, projectiles 0\n"
      "Tick 4700: state 26a7d120, units 4, players 2, projectiles 0\n"
      "Tick 4800: state 46abb8b7, units 4, players 2, projectiles 1\n"
      "Tick 4900: state 9908e720, units 4, players 2, projectiles 0\n"
      "Tick 5000: state 57725138, units 4, players 2, projectiles 0\n"
      "Tick 5100: state 76a086a5, units 4, players 2, projectiles 0\n"
      "Tick 5200: state 37fe1208, units 4, players 2, projectiles 0\n"
      "Tick 5300: state cf33f4bd, units 4, players 2, projectiles 0\n"
      "Tick 5400: state 537972d1, units 4, players 2, projectiles 0\n"
      "Tick 5500: state 332ee223, units 4, players 2, projectiles 0\n"
      "Tick 5600: state 90b945a2, units 4, players 2, projectiles 1\n"
      "Tick 5700: state f4e5ee6b, units 4, players 2, projectiles 0\n"
      "Tick 5800: state 559685f8, units 4, players 2, projectiles 0\n"
      "Tick 5900: state b9e43c74, units 4, players 2, projectiles 0\n"
      "Tick 6000: state a2d19896, units 4, players 2, projectiles 0\n"
      "Tick 6100: state 5ade510a, units 4, players 2, projectiles 0\n"
      "Tick 6200: state 010f58b7, units 4, players 2, projectiles 0\n"
      "Tick 6300: state b0a6a910, units 4, players 2, projectiles 0\n")
    file(WRITE "${oa_setup_path}-frame-gate.txt" ${oa_gate_stand}
      "Viewing seat 0, slot 74, build remaining 0.\n"
      "Model slot 74 at 256,216 layers 142,137..369,250 126,138..365,176 shadow projected\n"
      "Model slot 277 at 184,413 layers 153,366..214,443 empty shadow projected\n"
      "FINAL slot 54 ARAKING #14 XYZ 161845766,4128768,136848092 facing 23344 health 8035\n"
      "FINAL slot 74 ARANGATE #18 XYZ 168820736,4063232,57671680 facing 32768 health 1479\n"
      "FINAL slot 264 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680\n"
      "FINAL slot 277 TARNECRO #59 XYZ 164111747,4128768,70626220 facing 60165 health 16000\n"
      "MOVE slot 54 final XYZ 161845766,4128768,136848092 arrived at tick 5175\n"
      "SEARCH worked 69 seeds 50 expansions 2858\n"
      "${oa_panel_positions}0\n"
      "Battle view: 640x480 at 2320,633 pixels, visible units: 2.\n"
      "Blood drawn: 0 drops, 158 ground spots.\n"
      "Mixed shroud cells: 27.\n"
      "Ticks run: 6300 of 6300.\n")
    oa_skirmish_frame_check("Inner Circle" gate 6300
      403a64826e75ae9e387a734c2784f65d23fe7b1f6fc4f03a8252d859259f6aec
      22f47c9e3f9135e06467f034684858b801bd1284a9ff2f53cca1f98dc9947bc0
      gate --input-events "${oa_setup_path}-gate.json")

    file(WRITE "${oa_setup_path}-wreck.json" [=[
{"random_start_locations":false,"steps": [], "view_unit": 277, "moves": [
    {"tick": 1, "slot": 54, "x": 154, "z": 164},
    {"tick": 1280, "slot": 54, "x": 154, "z": 135},
    {"tick": 1610, "slot": 54, "x": 162, "z": 131},
    {"tick": 1770, "slot": 54, "x": 162, "z": 36},
    {"tick": 3200, "slot": 54, "x": 161, "z": 55, "build": "ARANGATE"},
    {"tick": 4200, "slot": 54, "x": 154, "z": 131}
]}
]=])
    file(WRITE "${oa_setup_path}-frame-wreck.txt" ${oa_gate_stand}
      "Tick 6400: state 52fc4417, units 4, players 2, projectiles 0\n"
      "Tick 6500: state f0c34d77, units 3, players 2, projectiles 0\n"
      "Viewing seat 1, slot 277, build remaining 0.\n"
      "Feature model 5 at 360,191 layers 246,156..473,225 empty shadow projected\n"
      "Model slot 277 at 256,217 layers 229,144..282,245 empty shadow projected\n"
      "FINAL slot 54 ARAKING #14 XYZ 161845766,4128768,136848092 facing 23344 health 8586\n"
      "FINAL slot 264 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680\n"
      "FINAL slot 277 TARNECRO #59 XYZ 162022778,4259840,59464876 facing 2471 health 16000\n"
      "MOVE slot 54 final XYZ 161845766,4128768,136848092 arrived at tick 5175\n"
      "SEARCH worked 71 seeds 50 expansions 2858\n"
      "${oa_panel_positions}0\n"
      "Battle view: 640x480 at 2216,658 pixels, visible units: 1.\n"
      "Blood drawn: 0 drops, 152 ground spots.\n"
      "Mixed shroud cells: 80.\n"
      "Ticks run: 6550 of 6550.\n")
    # The wreck picture moved with the aligned Taros gauge backgrounds.
    oa_skirmish_frame_check("Inner Circle" wreck 6550
      8e6cfe881a99a97091a3ca12c963cc8a85292c7ec464a1b485128364a6dc863d
      b20535a9d6593aa8abbbaefd42038120e34a4f2f0cdb5984710cd2cf2d0fc63d
      wreck --input-events "${oa_setup_path}-wreck.json")

    foreach(scene IN ITEMS aramon taros factory siege duel remains ruins spells-early spells-ready
        target-barracks target-tower target-cleared)
      if(scene MATCHES "^spells-")
        set(orders "${oa_setup_path}-builder.json")
      elseif(scene MATCHES "^(aramon|taros|factory|target-.*)$")
        set(orders "${oa_setup_path}-tower.json")
      else()
        set(orders "${oa_setup_path}-gate.json")
      endif()
      oa_add_kingdoms_native_check(native-kingdoms-skirmish-frame-${scene} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" --frame ${scene} "${orders}"
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
    endforeach()

    # One view from the first start marker, in the colours of the map's
    # kingdom. Castle reaches the top edge, Iapur Narrows the left edge of a
    # wide map.
    function(oa_kingdoms_terrain_check id map cells start origin kingdom digest)
      set(path "${oa_kingdoms_checks}/terrain-${id}")
      file(WRITE "${path}.txt" "Total Annihilation: Kingdoms\nArchives mounted: 16\n"
        "Terrain: ${map}, ${cells} cells\nStartPos1: ${start} cells\n"
        "View: 1280x960 at ${origin} pixels\nColours: palettes/${kingdom}.pcx\n"
        "Ground textures only. No match was started.\n")
      oa_add_kingdoms_native_check(native-kingdoms-terrain-${id} ${oa_kingdoms_start_check}
        --status 0 --stdout "${path}.txt" --home "${path}-home" ${oa_kingdoms_window}
        --picture "${path}.ppm" --size 1280x960 --sha256 ${digest}
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
        --terrain "${map}" --snapshot "${path}.ppm")
    endfunction()
    oa_kingdoms_terrain_check(castle Castle 544x544 67,31 416,0 aramon
      e7613ea08ed1549881e135a86446ea9f929bca907c509ee3a006267e874cd8b7)

    # Thirty minutes of Castle. Every desktop pump draws. The view scrolls, and the
    # ground keeps to the budget of a machine of 256 MiB. The commit is the engine
    # build stamp, printed for the log and not part of the pass line.
    set(oa_castle_budget "${oa_kingdoms_checks}/castle-budget")
    file(WRITE "${oa_castle_budget}.conf"
      "open-annihilation-preferences 1\n"
      "\"GameOptions\\\\FavoriteUnitsPerPlayer\" \"500\"\n")
    # The command is the runner, not the game: a game command would gain
    # --data-dir, which this start refuses.
    oa_add_kingdoms_native_check(native-kingdoms-castle-budget ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_castle_budget.py" --
      $<TARGET_FILE:oa-game>
      --game kingdoms --skip-intro --mute --headless-check
      --terrain Castle --match-ticks 54000 --seed 7
      --snapshot "${oa_castle_budget}.ppm"
      --preferences-file "${oa_castle_budget}.conf")
    # A configure without the Kingdoms directory does not register the test.
    if(TEST native-kingdoms-castle-budget)
      set_property(TEST native-kingdoms-castle-budget APPEND PROPERTY ENVIRONMENT
        "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software"
        "OA_CASTLE_CHECK=1")
      set_tests_properties(native-kingdoms-castle-budget PROPERTIES
        TIMEOUT 1800
        PASS_REGULAR_EXPRESSION
          "Castle budget: peak [0-9]+ slowest [0-9]+ units [0-9]+ cache [0-9]+/4096 evict [1-9][0-9]* pool 500"
        FAIL_REGULAR_EXPRESSION "Castle budget exceeded;Castle picture mismatch")
    endif()
    oa_kingdoms_terrain_check(iapur "Iapur Narrows" 512x128 11,68 0,608 zhon
      96b43c4af3122cdc6c726c44c5045b637a18b8162b15f17e84d838bf606eafe4)
    oa_kingdoms_terrain_check(spine "Sea Dragon Spine" 320x320 149,22 1728,0 veruna
      015184aa24bb18f0d4468f73a777591f31a98deba68222df7f23c29a35478360)

    # A Schema map with both view offsets nonzero.
    oa_kingdoms_terrain_check(alkhest "Alkhest Quadrille" 322x328 49,55 128,384 taros
      de4dbc6c4fd9784e9131cdf9918af61c52c532324288b9a592cf4af1a626c877)

    # The map the original game's pictures of open ground were compared with.
    set(oa_abnar_digest 4ed2730ceda3367ac7e074cd25c2d24dfeae0bf510921d4c3492d10a5c9aad57)
    oa_kingdoms_terrain_check(abnar "Abnar's Terrace" 288x224 37,190 0,2560 veruna
      "${oa_abnar_digest}")

    function(oa_add_kingdoms_battle_snapshot name)
      oa_add_kingdoms_native_check(${name} ${ARGN})
      if(TEST ${name})
        set_property(TEST ${name} APPEND PROPERTY LABELS kingdoms-battle-snapshots)
      endif()
    endfunction()

    # Exercise the same frozen desktop and trace through the selected renderer.
    # The ground check supplies the renderer, turn and list of possible backends.
    # `counts` is what the turned view draws of the scene: models, pictures,
    # shadows of models, points and lines.
    function(oa_kingdoms_battle_renderer scene counts map report ticks trace pin)
      set(battle_outputs "")
      set(battle "${oa_setup_path}-${scene}-${mode}")
      file(READ "${oa_setup_path}-frame-${report}.txt" desktop)
      set(battle_digest --sha256 ${pin})
      set(card "")
      set(ladder "Renderer ladder: ${renderer}, 0 differing pixels.\n")
      if(mode STREQUAL "full-3d")
        # The ladder's rule holds the card's picture, which blends more finely.
        set(battle_digest "")
        set(card "Card scene: 640x480, N terrain quads, N sprites, N meshes, N shadows, N shroud tiles.\n")
        string(CONCAT ladder ${oa_card_ladder})
        if(scene IN_LIST oa_smoothed_scenes)
          set(battle_digest --preference "VisualOptions\\AntiAlias" 0)
        endif()
      endif()
      set(objects "")
      set(first_turned "")
      if(turn)
        # The log has the first turned frame as it is drawn, ahead of the
        # report, which is written when the run ends.
        string(CONCAT first_turned "3D view: drawing the first turned frame\n"
          "3D view: the first turned frame is drawn\n")
        set(battle_digest "")
        set(ladder "")
        string(REPLACE " " ";" counts "${counts}")
        list(GET counts 0 models)
        list(GET counts 1 pictures)
        list(GET counts 2 shadows)
        list(GET counts 3 points)
        list(GET counts 4 lines)
        string(CONCAT objects "Turned view: 512x432 at zoom 1, N ground triangles, ${models} models, "
          "${pictures} sprites, ${shadows} shadows, ${points} points, ${lines} lines.\n")
        # The turned view reaches past the window. It draws the blood on the
        # ground there, and names a model that stands there.
        set(spots_fire 80 81)
        set(spots_flight 9 10)
        set(spots_hit 9 10)
        set(spots_gate 158 199)
        set(spots_wreck 152 199)
        if(DEFINED spots_${scene})
          list(GET spots_${scene} 0 window_spots)
          list(GET spots_${scene} 1 reached_spots)
          string(REPLACE ", ${window_spots} ground spots" ", ${reached_spots} ground spots"
            desktop "${desktop}")
        endif()
        if(scene STREQUAL "fire")
          string(REGEX REPLACE "(Model slot 130 at [^\n]*\n)"
            "\\1Model slot 264 at -87,233 layers -130,186..-45,276 -121,120..-54,262 shadow projected\n"
            desktop "${desktop}")
        elseif(scene STREQUAL "wreck")
          string(REGEX REPLACE "(Feature model 5 at [^\n]*\n)"
            "\\1Model slot 264 at -168,-97 layers -211,-144..-126,-54 -202,-210..-135,-68 shadow projected\n"
            desktop "${desktop}")
        endif()
      endif()
      # The king's health plate is the 32 by 5 bar under his model. It follows
      # him in a turned view, and its pixels stay the same.
      if(scene STREQUAL "health")
        set(plate 195 271)
        if(turn)
          set(plate 206 279)
        endif()
        list(APPEND battle_digest --region ${plate} 32 5
          9eb5b6b368a8fe78194aaeae5fa705af0ccb2db256f3198348dc2f0209ffd919)
      elseif(scene STREQUAL "drag")
        # Both strokes across the top of the pointer rectangle, including its corners.
        list(APPEND battle_digest --region 202 119 107 2
          d5efbdf2a3493fc560eadfee62df465cd483ab8ec8e45cac4739fc85b9aa9268)
      endif()
      foreach(backend IN LISTS backends)
        list(LENGTH battle_outputs index)
        set(result "Renderer: ${renderer} (${backend})\n")
        string(APPEND result "${card}${objects}${ladder}")
        string(REGEX REPLACE "(Mixed shroud cells: [0-9]+\\.\n)([BR][a-z]+[ a-z]*: [^\n]*\n)*" "\\1${result}"
          selected "${desktop}")
        file(WRITE "${battle}-${index}.txt" "${first_turned}${selected}")
        list(APPEND battle_outputs --stdout "${battle}-${index}.txt")
      endforeach()
      # The rotated view checks its desktop and its reset against Software.
      oa_add_kingdoms_battle_snapshot(native-kingdoms-${scene}-${mode} ${oa_kingdoms_start_check}
        --status 0 ${battle_outputs} --home "${battle}-home" ${oa_kingdoms_window}
        --picture "${battle}.ppm" --size 640x480 ${battle_digest} --trace "${battle}.oat" "${trace}"
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
        --terrain "${map}" --resolution 640x480 --match-ticks ${ticks} --seed 7
        ${ARGN} --trace-digest "${battle}.oat" --renderer=${renderer} ${check}
        --snapshot "${battle}.ppm")
    endfunction()

    # At the classic angle and native scale every pixel of the ground must
    # match the software picture. Each case also checks the path used to draw
    # it. The cases of the turned view draw the same battle from another side.
    function(oa_kingdoms_ground_renderer mode)
      set(path "${oa_kingdoms_checks}/ground-${mode}")
      set(check --check-renderer-ladder)
      set(digest --sha256 ${oa_abnar_digest})
      set(turn "")
      set(renderer "${mode}")
      if(mode MATCHES "-turned$")
        string(REPLACE "-turned" "" renderer "${mode}")
        set(check --check-live-renderer)
        set(digest "")
        set(turn "Turned view: 1280x960 at zoom 1, N ground triangles, 0 models, 0 sprites, 0 shadows, 0 points, 0 lines.\n")
      endif()
      set(card "")
      set(ladder "Renderer ladder: ${renderer}, 0 differing pixels.\n")
      if(turn)
        set(ladder "")
      endif()
      if(mode STREQUAL "full-3d")
        set(card "Card scene: 1280x960, N terrain quads, N sprites, N meshes, N shadows, N shroud tiles.\n")
      endif()
      set(outputs "")
      foreach(backend IN LISTS ARGN)
        list(LENGTH outputs index)
        set(expected "${path}-${index}.txt")
        file(WRITE "${expected}" "Total Annihilation: Kingdoms\nArchives mounted: 16\n"
          "Terrain: Abnar's Terrace, 288x224 cells\nStartPos1: 37,190 cells\n"
          "Renderer: ${renderer} (${backend})\n${card}${turn}${ladder}"
          "View: 1280x960 at 0,2560 pixels\nColours: palettes/veruna.pcx\n"
          "Ground textures only. No match was started.\n")
        list(APPEND outputs --stdout "${expected}")
      endforeach()
      set(backends ${ARGN})
      if(NOT turn)
        oa_add_kingdoms_battle_snapshot(native-kingdoms-play-${mode} ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_battle.py" play ${renderer} ${backends}
          $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
      else()
        oa_add_kingdoms_native_check(native-kingdoms-tall-${mode} ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_battle.py" tall ${renderer}
          $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
      endif()
      oa_kingdoms_battle_renderer(battle "1 5 1 0 0" ${oa_replay_100})
      oa_kingdoms_battle_renderer(pointer "1 5 1 0 0" ${oa_replay_pointer})
      oa_kingdoms_battle_renderer(walking "1 5 1 0 0" ${oa_replay_walking})
      oa_kingdoms_battle_renderer(stationary "1 5 1 0 0" ${oa_replay_stationary})
      oa_kingdoms_battle_renderer(construction "2 16 1 0 0" ${oa_replay_construction})
      oa_kingdoms_battle_renderer(complete "2 5 2 0 0" ${oa_replay_complete})
      oa_kingdoms_battle_renderer(builder "1 5 1 0 12" ${oa_replay_builder})
      oa_kingdoms_battle_renderer(health "2 16 1 0 0" ${oa_replay_health})
      oa_kingdoms_battle_renderer(selected "1 5 1 0 12" ${oa_replay_selected})
      oa_kingdoms_battle_renderer(product "3 6 2 0 0" ${oa_replay_product})
      oa_kingdoms_battle_renderer(drag "1 5 1 0 0" ${oa_replay_drag})
      oa_kingdoms_battle_renderer(flight "3 10 2 9 0" ${oa_replay_flight})
      oa_kingdoms_battle_renderer(hit "3 11 2 14 0" ${oa_replay_hit})
      oa_kingdoms_battle_renderer(wall "2 9 2 0 0" ${oa_replay_wall})
      oa_kingdoms_battle_renderer(tower "2 21 2 0 0" ${oa_replay_tower})
      oa_kingdoms_battle_renderer(destruct "1 4 1 0 0" ${oa_replay_destruct})
      oa_kingdoms_battle_renderer(fire "3 13 4 84 0" ${oa_replay_fire})
      oa_kingdoms_battle_renderer(gate "2 13 2 161 0" ${oa_replay_gate})
      oa_kingdoms_battle_renderer(wreck "2 4 2 152 0" ${oa_replay_wreck})
      foreach(scene IN ITEMS aramon taros factory factory-late siege duel remains ruins
          lightning burst victory defeat victory-close defeat-close alkhest
          darien darien-selection darien-shots darien-death darien-wreck)
        oa_add_kingdoms_battle_snapshot(native-kingdoms-${scene}-${mode} ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_battle.py"
          ${scene} "${oa_setup_path}" ${renderer} ${check} ${backends} --
          $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
      endforeach()
      # The king's lightning in flight: a bolt on the screen, which the turned
      # view draws too. Full 3D from above does not carry it yet. The card's lines lie up to a pixel off the device's, and
      # where the three colours of a bolt cross, two pixels of this frame fall
      # outside the blend rule.
      if(NOT mode MATCHES "3d" OR mode MATCHES "-turned$")
        oa_add_kingdoms_battle_snapshot(native-kingdoms-bolt-${mode} ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_battle.py"
          bolt "${oa_setup_path}" ${renderer} ${check} ${backends} --
          $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
      endif()
      # Blood drawn and landed through the same encounter, and none with the
      # option off. One renderer carries them: every renderer draws the
      # points the shots scene pins.
      if(mode STREQUAL "software")
        foreach(scene IN ITEMS darien-blood darien-shots-off)
          oa_add_kingdoms_battle_snapshot(native-kingdoms-${scene}-${mode} ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_battle.py"
            ${scene} "${oa_setup_path}" ${renderer} ${check} ${backends} --
            $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
        endforeach()
      endif()
      oa_add_kingdoms_native_check(native-kingdoms-renderer-${mode} ${oa_kingdoms_start_check}
        --status 0 ${outputs} --home "${path}-home" ${oa_kingdoms_window}
        --picture "${path}.ppm" --size 1280x960 ${digest}
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
        --terrain "Abnar's Terrace" --renderer=${renderer} ${check} --snapshot "${path}.ppm")
    endfunction()
    oa_kingdoms_ground_renderer(software "software")
    oa_kingdoms_ground_renderer(hardware-2d "SDL software texture")
    oa_kingdoms_ground_renderer(full-3d "SDL software card executor")
    oa_kingdoms_ground_renderer(full-3d-turned "live GPU" "CPU depth fallback")

    oa_add_kingdoms_native_check(native-kingdoms-card-fidelity ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_card_fidelity.py"
      $<TARGET_FILE:oa-game> "${oa_setup_path}")
    if(TEST native-kingdoms-card-fidelity)
      set_tests_properties(native-kingdoms-card-fidelity PROPERTIES TIMEOUT 300)
    endif()
    # A graphics pack's model in a Full 3D battle: a lodestone drawn from the
    # pack while it is built, finished and damaged, for two owners, and a
    # hall whose model lacks its pieces drawn as the game draws it.
    # The pack may raise the battle's peak memory by 8 MiB (KiB) at most: a
    # peak also counts mapped pages of the game's file, which move by 2 to 4
    # MiB between runs. Only a build that lays memory out as a player's does
    # is held to it.
    set(oa_pack_models_memory)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT OA_SANITIZERS)
      set(oa_pack_models_memory --pack-memory 8192)
    endif()
    oa_add_kingdoms_native_check(native-kingdoms-pack-models ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_pack_models.py"
      card ${oa_pack_models_memory} $<TARGET_FILE:oa-game>
      --game kingdoms --headless-check --skip-intro --mute --seed 7)
    # Bright colours of a pack's, in the light, as Software shows them.
    oa_add_kingdoms_native_check(native-kingdoms-pack-models-bright ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_pack_models.py"
      bright $<TARGET_FILE:oa-game>
      --game kingdoms --headless-check --skip-intro --mute --seed 7)
    # The same lodestones as Software and Hardware 2D draw them, and a zombie
    # a pack gives a model of, in the ice.
    oa_add_kingdoms_native_check(native-kingdoms-pack-models-processor ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_pack_models.py"
      processor ${oa_pack_models_memory} $<TARGET_FILE:oa-game>
      --game kingdoms --headless-check --skip-intro --mute --seed 7)
    # And each owner's finished one as the turned view draws it, with the
    # pack's own pictures.
    oa_add_kingdoms_native_check(native-kingdoms-pack-models-turned ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_pack_models.py"
      turned $<TARGET_FILE:oa-game>
      --game kingdoms --headless-check --skip-intro --mute --seed 7)
    oa_add_kingdoms_native_check(native-kingdoms-pack-models-ice ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_pack_models.py"
      ice $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>
      --game kingdoms --headless-check --skip-intro --mute --seed 7)
    # In Full 3D: the zombie in the ice, a lodestone about to be placed, and
    # the pieces of a zombie blown apart, which stay the game's own.
    oa_add_kingdoms_native_check(native-kingdoms-pack-models-scenes ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_pack_models.py"
      scenes $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>
      --game kingdoms --headless-check --skip-intro --mute --seed 7)
    foreach(check IN ITEMS native-kingdoms-pack-models native-kingdoms-pack-models-processor
        native-kingdoms-pack-models-turned native-kingdoms-pack-models-ice
        native-kingdoms-pack-models-scenes native-kingdoms-pack-models-bright)
      if(TEST ${check})
        set_tests_properties(${check} PROPERTIES TIMEOUT 600 PROCESSORS 3)
      endif()
    endforeach()

    # A pack's pictures of a unit's skin, a flame and the whole map in a Full
    # 3D battle, from above and turned. Software and Hardware 2D show none,
    # the match is the same with the pack, and the frame without the pack
    # comes back once it is removed.
    oa_add_kingdoms_native_check(native-kingdoms-packs ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_packs.py"
      card $<TARGET_FILE:oa-game>
      --game kingdoms --headless-check --skip-intro --mute --seed 7)
    oa_add_kingdoms_native_check(native-kingdoms-packs-turned ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_packs.py"
      turned $<TARGET_FILE:oa-game>
      --game kingdoms --headless-check --skip-intro --mute --seed 7)
    # The pack's sun for the map on a unit in both views, and, where SDL
    # reaches a graphics device, its shadows on the turned ground. Where the
    # build compiles shaders as well, the pack's unit shader and the reference
    # shader Predator Cloak in both views.
    foreach(part IN ITEMS sun shadows shader)
      oa_add_kingdoms_native_check(native-kingdoms-packs-${part} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_packs.py"
        ${part} $<TARGET_FILE:oa-game>
        --game kingdoms --headless-check --skip-intro --mute --seed 7)
    endforeach()
    oa_add_kingdoms_native_check(native-kingdoms-packs-cloak ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_packs.py"
      cloak $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>
      --game kingdoms --headless-check --skip-intro --mute --seed 7)
    # A pack's sun on the first battle from the menu, none from a pack turned
    # off in an earlier run, and either switched during the battle.
    oa_add_kingdoms_native_check(native-kingdoms-packs-sun-switch ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_packs.py"
      sun-switch $<TARGET_FILE:oa-game>
      --game kingdoms --headless-check --skip-intro --mute --seed 7)
    foreach(check IN ITEMS native-kingdoms-packs native-kingdoms-packs-turned
        native-kingdoms-packs-sun native-kingdoms-packs-shadows native-kingdoms-packs-shader
        native-kingdoms-packs-cloak native-kingdoms-packs-sun-switch)
      if(TEST ${check})
        set_tests_properties(${check} PROPERTIES TIMEOUT 300 PROCESSORS 3 SKIP_RETURN_CODE 77)
      endif()
    endforeach()

    # A battle at Enhanced anti-aliasing 2x and 4x, from above, zoomed out and
    # turned: the card's picture, reduced from the level's samples, against
    # Software's and against the same view at 8x, and no seam along a tile's edge.
    oa_add_kingdoms_native_check(native-kingdoms-aa ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_aa.py"
      $<TARGET_FILE:oa-game> "${oa_setup_path}")
    if(TEST native-kingdoms-aa)
      set_tests_properties(native-kingdoms-aa PROPERTIES TIMEOUT 600 PROCESSORS 5)
    endif()

    # The enhanced Kingdoms models in a running battle: each unit of the
    # graphics pack by itself, then a match and a saved battle. The pack is the
    # file OA_KINGDOMS_ENHANCED_MODELS names; without it each part skips. The
    # Heart of Thesh stands in a late chapter, which the campaign's own test
    # program opens and saves.
    foreach(scene IN ITEMS
        aramon-lodestone taros-lodestone veruna-lodestone zhon-lodestone
        aramon-divine-lodestone taros-divine-lodestone veruna-divine-lodestone
        zhon-divine-lodestone sacred-fire death-totem heart-of-thesh)
      set(oa_enhanced_options)
      if(scene STREQUAL "heart-of-thesh")
        if(NOT TARGET oa-kingdoms-app-data-test)
          continue()
        endif()
        set(oa_enhanced_options --chapters $<TARGET_FILE:oa-kingdoms-app-data-test>)
      endif()
      oa_add_kingdoms_native_check(native-kingdoms-enhanced-models-${scene} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_enhanced_models.py" pictures
        $<TARGET_FILE:oa-game> --scene ${scene} ${oa_enhanced_options})
      list(APPEND oa_enhanced_checks native-kingdoms-enhanced-models-${scene})
    endforeach()
    foreach(part IN ITEMS match saved)
      oa_add_kingdoms_native_check(native-kingdoms-enhanced-models-${part} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_enhanced_models.py" ${part}
        $<TARGET_FILE:oa-game>)
      list(APPEND oa_enhanced_checks native-kingdoms-enhanced-models-${part})
    endforeach()
    foreach(name IN LISTS oa_enhanced_checks)
      if(TEST ${name})
        oa_kingdoms_enhanced_models_tests(${name})
        set_tests_properties(${name} PROPERTIES TIMEOUT 900 PROCESSORS 4)
      endif()
    endforeach()

    function(oa_kingdoms_terrain_refusal id status message)
      set(path "${oa_kingdoms_checks}/terrain-${id}")
      file(WRITE "${path}.txt" "${message}\n")
      oa_add_kingdoms_native_check(native-kingdoms-terrain-${id} ${oa_kingdoms_start_check}
        --status ${status} --stderr "${path}.txt" --absent "${path}.ppm"
        --home "${path}-home" ${oa_kingdoms_window}
        -- $<TARGET_FILE:oa-game> --skip-intro --mute --snapshot "${path}.ppm" ${ARGN})
    endfunction()
    set(oa_terrain_usage
      "--terrain needs --headless-check and --snapshot, one frame and no --input-events.")
    oa_kingdoms_terrain_refusal(flat-turn 1 "Kingdoms could not start: The turned terrain needs a 3D renderer."
      --game kingdoms --headless-check --terrain "Abnar's Terrace" --renderer=software
      --check-live-renderer)
    oa_kingdoms_terrain_refusal(no-map 2 "${oa_match_usage}"
      --game kingdoms --headless-check --match-ticks 0)
    oa_kingdoms_terrain_refusal(match-window 2 "${oa_match_usage}"
      --game kingdoms --terrain Castle --frames 1 --match-ticks 1)
    oa_kingdoms_terrain_refusal(missing 1 "Could not find maps/Absent Map.ota."
      --game kingdoms --headless-check --terrain "Absent Map")
    file(WRITE "${oa_setup_path}-sides.json" [=[{"steps":[],"sides":{"player":"Aramon","computer":"Lifeforms"}}]=])
    oa_kingdoms_terrain_refusal(unplayable 1 "Unknown or unplayable side: Lifeforms."
      --game kingdoms --headless-check --terrain "Inner Circle" --resolution 640x480
      --match-ticks 0 --input-events "${oa_setup_path}-sides.json")
    oa_kingdoms_terrain_refusal(path 2 "--terrain takes a map name without a path."
      --game kingdoms --headless-check --terrain ../Castle)
    oa_kingdoms_terrain_refusal(frames 2 "${oa_terrain_usage}"
      --game kingdoms --headless-check --terrain Castle --frames 2)
    oa_kingdoms_terrain_refusal(events 2 "${oa_terrain_usage}"
      --game kingdoms --headless-check --terrain Castle --input-events events.json)
    oa_kingdoms_terrain_refusal(window 2 "${oa_terrain_usage}"
      --game kingdoms --terrain Castle --frames 1)
    oa_kingdoms_terrain_refusal(totala 2 "--terrain requires --game kingdoms."
      --game totala --headless-check --terrain Castle)
    file(WRITE "${oa_kingdoms_checks}/terrain-usage.txt" "${oa_terrain_usage}\n")
    oa_add_kingdoms_native_check(native-kingdoms-terrain-no-snapshot ${oa_kingdoms_start_check}
      --status 2 --stderr "${oa_kingdoms_checks}/terrain-usage.txt"
      --home "${oa_kingdoms_checks}/terrain-no-snapshot-home" ${oa_kingdoms_window}
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
      --terrain Castle)

    # The pointer, driven by an input file of the automation endpoint's
    # events (--input-events). Each run holds the game to its exit status,
    # its whole standard output and its picture: the pointer where the
    # original's capture of the main menu has it (1,0), with and without a window; the pointer
    # over each button, its help caption on the help line; Exit held, shown
    # pressed; Exit pressed, dragged off and let go off it, which does
    # nothing; Escape, which the main menu's help text gives no control;
    # Options opened, then dismissed with Escape;
    # Options opened and cancelled before hovering over Play Story;
    # Play the Adventure opening the campaign chooser;
    # Options clicked and the campaign book opened and closed;
    # and Exit clicked, which ends the game with status 0 before the frames
    # asked for, so no snapshot is written. The pointer and hover runs move
    # the pointer just before their last frame, so that frame differs from
    # the one before it and its snapshot is the last frame's.
    function(oa_kingdoms_input_check name frames picture)
      cmake_parse_arguments(PARSE_ARGV 3 check "HEADLESS;PREVIEW" "" "OUTPUT;STEPS;ARGS")
      # A value given in parts is one text: the parts hold no list separator.
      string(REPLACE ";" "" steps "${check_STEPS}")
      string(REPLACE ";" "" output "${check_OUTPUT}")
      set(input "${oa_kingdoms_checks}/${name}.json")
      # PREVIEW lets F2 show the battle menu's panels with no battle on.
      set(preview "")
      if(check_PREVIEW)
        set(preview "\"battle_menu_preview\": true, ")
      endif()
      file(WRITE "${input}" "{${preview}\"steps\": [${steps}]}\n")
      set(shot "${oa_kingdoms_checks}/${name}.ppm")
      if(picture STREQUAL "absent")
        set(expect --absent "${shot}")
      else()
        set(expect --picture "${shot}" --size 640x480 --sha256 ${picture})
      endif()
      if(check_HEADLESS)
        set(run --headless-check)
        set(where "The frame is not presented: this run has no window.\n")
      else()
        set(run)
        set(where "The frame is presented in the window.\n")
      endif()
      file(WRITE "${oa_kingdoms_checks}/${name}.txt" ${oa_kingdoms_menu} ${where}
        ${oa_kingdoms_last} ${output})
      if(name STREQUAL "menu-adventure")
        list(APPEND expect --campaign-route)
      endif()
      oa_add_kingdoms_native_check(native-kingdoms-${name} ${oa_kingdoms_start_check} --status 0
        --stdout "${oa_kingdoms_checks}/${name}.txt" --home "${oa_kingdoms_checks}/${name}-home"
        ${oa_kingdoms_window} ${expect}
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute ${run} --frames ${frames}
        --snapshot "${shot}" --input-events "${input}" ${check_ARGS})
      set(oa_kingdoms_menu_checks ${oa_kingdoms_menu_checks} native-kingdoms-${name}
        PARENT_SCOPE)
    endfunction()
    set(oa_kingdoms_capture_pointer
      "{\"frame\": 2, \"events\": [{\"kind\": \"pointer_move\", \"x\": 1, \"y\": 0}]}")
    oa_kingdoms_input_check(menu-pointer 2 04d93f8adc15284b99ac54d33997b578c85fecf1658f5ff6de2e2c9c4f0485ab STEPS "${oa_kingdoms_capture_pointer}")
    oa_kingdoms_input_check(menu-pointer-headless 2 04d93f8adc15284b99ac54d33997b578c85fecf1658f5ff6de2e2c9c4f0485ab
      STEPS "${oa_kingdoms_capture_pointer}" HEADLESS)
    foreach(hover IN ITEMS
        "options:553:434:5f9f3f373c6cc5fa3d842c820791bc30fb07831360b98193dcb1df13c1a1795c"
        "exit:87:432:e94eec71626d8b65c78b6a27f9ed72eebb0a574efd4766081803353284ce0cf1"
        "play-computer:121:298:874fb5a24d7012a7011e470ac30a3a150dd12d216ce023aa4a48e0dc044840eb"
        "play-story:320:300:db1f7fa7ab96cb1f7aa311c6482edcfe88c55f7d22d9666d58421c935885d02f"
        "play-player:518:300:f2cbb81d15c75c786343093513b2f2e5f81df02f2c6d9c663868b433c3ddef1a"
        "credits:159:107:3c741cadd455383678be05131fc8aeb4d7d61c33debc23142a136a792c9175f0")
      string(REPLACE ":" ";" hover "${hover}")
      list(GET hover 0 control)
      list(GET hover 1 x)
      list(GET hover 2 y)
      list(GET hover 3 digest)
      oa_kingdoms_input_check(menu-hover-${control} 2 ${digest} STEPS
        "{\"frame\": 2, \"events\": [{\"kind\": \"pointer_move\", \"x\": ${x}, \"y\": ${y}}]}")
    endforeach()
    set(oa_kingdoms_onto_exit
      "{\"frame\": 1, \"events\": [{\"kind\": \"pointer_move\", \"x\": 87, \"y\": 432}]}")
    # The press comes before frame 2, so frame 2 already shows it, and the
    # snapshot is of frame 3.
    oa_kingdoms_input_check(menu-exit-pressed 3 8f501f440aba1882ca6332f66fa9b1854fb476a60c853adff4f0733589601f5c STEPS
      "${oa_kingdoms_onto_exit}, {\"frame\": 2, \"events\": [{\"kind\": \"button_down\"}]}")
    oa_kingdoms_input_check(menu-exit-dragged-off 5 10e637a25b668d7a4baacce628925f3442b5f9edabe25c64e44f1f6b1bad0c65 STEPS
      "${oa_kingdoms_onto_exit}, {\"frame\": 2, \"events\": [{\"kind\": \"button_down\"}]}, "
      "{\"frame\": 3, \"events\": [{\"kind\": \"pointer_move\", \"x\": 300, \"y\": 300}]}, "
      "{\"frame\": 4, \"events\": [{\"kind\": \"button_up\"}]}")
    # A named preferences file keeps the original game's Escape: the player's own
    # file opens the pause menu's preview instead (docs/settings.md).
    file(WRITE "${oa_kingdoms_checks}/menu-escape.conf" "open-annihilation-preferences 1\n"
      "\"open-annihilation.update-check\" \"never\"\n"
      "\"open-annihilation.content-updates\" \"never\"\n")
    oa_kingdoms_input_check(menu-escape 3 e94eec71626d8b65c78b6a27f9ed72eebb0a574efd4766081803353284ce0cf1
      ARGS --preferences-file "${oa_kingdoms_checks}/menu-escape.conf" STEPS
      "${oa_kingdoms_onto_exit}, {\"frame\": 2, \"events\": [{\"kind\": \"key_down\", "
      "\"scancode\": 41, \"keycode\": 27}, {\"kind\": \"key_up\", \"scancode\": 41, "
      "\"keycode\": 27}]}")
    oa_kingdoms_input_check(menu-options-cancel 6 2bb3b0cb6a4823db751e2979e521426e0e2d19947f4bc9e13ac6a9f0c0cfc3f2
      OUTPUT "Options page interfaceoptions\nOptions cancelled\n"
      STEPS "{\"frame\": 2, \"events\": [{\"kind\": \"button_down\", \"x\": 553, \"y\": 434}]}, "
      "{\"frame\": 3, \"events\": [{\"kind\": \"button_up\"}]}, "
      "{\"frame\": 4, \"events\": [{\"kind\": \"button_down\", \"x\": 139, \"y\": 369}, "
      "{\"kind\": \"button_up\"}]}, "
      "{\"frame\": 5, \"events\": [{\"kind\": \"pointer_move\", \"x\": 320, \"y\": 300}]}")
    # Keep each open dialog and its dimmed background in the snapshot.
    set(oa_options_steps "")
    set(oa_options_output "")
    foreach(page IN ITEMS
        "options:2:553:434:019af176a9b3059ea715813d3a0067f3c828b9aa4261de9616b10b5dca6f3e34"
        "soundoptions:3:355:125:66fed52b134d8217c35a3481a116bd682429550a05a660c35b4c6b5a9a27cff2"
        "musicoptions:4:275:125:49de7ea93923e09b50144adb566b5fe8c227f4b605d9f17f64ae032ebf18262b"
        "interfaceoptions:5:210:125:019af176a9b3059ea715813d3a0067f3c828b9aa4261de9616b10b5dca6f3e34"
        "visualoptions:6:425:125:6780511f0426ee3ff335c13e5d465997f6793b54600799b6c21ed41ebbffa281")
      string(REPLACE ":" ";" parts "${page}")
      list(GET parts 0 scene)
      list(GET parts 1 frame)
      list(GET parts 2 x)
      list(GET parts 3 y)
      list(GET parts 4 digest)
      if(scene STREQUAL "options")
        set(label interfaceoptions)
      else()
        set(label "${scene}")
        string(APPEND oa_options_steps ", ")
      endif()
      string(APPEND oa_options_output "Options page ${label}\n")
      string(APPEND oa_options_steps
        "{\"frame\":${frame},\"events\":[{\"kind\":\"button_down\",\"x\":${x},\"y\":${y}},"
        "{\"kind\":\"button_up\"},{\"kind\":\"pointer_move\",\"x\":1,\"y\":1}]}")
      math(EXPR frames "${frame} + 1")
      oa_kingdoms_input_check(menu-open-${scene} ${frames} ${digest}
        HEADLESS OUTPUT "${oa_options_output}" STEPS "${oa_options_steps}")
    endforeach()
    oa_kingdoms_input_check(menu-options 10 2bb3b0cb6a4823db751e2979e521426e0e2d19947f4bc9e13ac6a9f0c0cfc3f2
      HEADLESS OUTPUT "Options page interfaceoptions\nOptions page musicoptions\n"
      "Options page soundoptions\nOptions page visualoptions\nOptions page interfaceoptions\n"
      "Options saved\n"
      STEPS
      "{\"frame\":2,\"events\":[{\"kind\":\"button_down\",\"x\":553,\"y\":434},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":3,\"events\":[{\"kind\":\"button_down\",\"x\":275,\"y\":125},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":4,\"events\":[{\"kind\":\"button_down\",\"x\":355,\"y\":125},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":5,\"events\":[{\"kind\":\"button_down\",\"x\":425,\"y\":125},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":6,\"events\":[{\"kind\":\"button_down\",\"x\":391,\"y\":199},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":7,\"events\":[{\"kind\":\"button_down\",\"x\":210,\"y\":125},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":8,\"events\":[{\"kind\":\"button_down\",\"x\":500,\"y\":368},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":9,\"events\":[{\"kind\":\"pointer_move\",\"x\":320,\"y\":300}]}")
    oa_kingdoms_input_check(menu-pause-options 10 2bb3b0cb6a4823db751e2979e521426e0e2d19947f4bc9e13ac6a9f0c0cfc3f2
      HEADLESS PREVIEW OUTPUT "OA screen f2menusingleplayer\nGame information preview page gamesettings\n"
      "Game information closed\nOptions page interfaceoptions\nOptions cancelled\n"
      "OA screen mainmenu1\n"
      STEPS
      "{\"frame\":2,\"events\":[{\"kind\":\"key_down\",\"scancode\":59,\"keycode\":1073741883}]}, "
      "{\"frame\":3,\"events\":[{\"kind\":\"button_down\",\"x\":188,\"y\":137},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":4,\"events\":[{\"kind\":\"button_down\",\"x\":334,\"y\":119},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":5,\"events\":[{\"kind\":\"button_down\",\"x\":476,\"y\":350},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":6,\"events\":[{\"kind\":\"button_down\",\"x\":104,\"y\":138},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":7,\"events\":[{\"kind\":\"button_down\",\"x\":139,\"y\":369},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":8,\"events\":[{\"kind\":\"button_down\",\"x\":450,\"y\":210},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":9,\"events\":[{\"kind\":\"pointer_move\",\"x\":320,\"y\":300}]}")
    # The installed Options button opens the game dialog. Ctrl+, opens OA Settings.
    oa_kingdoms_input_check(menu-options-return 6 2bb3b0cb6a4823db751e2979e521426e0e2d19947f4bc9e13ac6a9f0c0cfc3f2
      OUTPUT "OA screen oa_settings\nOA screen mainmenu1\n"
      STEPS "{\"frame\": 2, \"events\": [{\"kind\": \"key_down\", \"scancode\": 224, \"keycode\": 1073742048}]}, "
      "{\"frame\": 3, \"events\": [{\"kind\": \"key_down\", \"scancode\": 54, \"keycode\": 44}, "
      "{\"kind\": \"key_up\", \"scancode\": 54, \"keycode\": 44}, "
      "{\"kind\": \"key_up\", \"scancode\": 224, \"keycode\": 1073742048}]}, "
      "{\"frame\": 4, \"events\": [{\"kind\": \"key_down\", \"scancode\": 41, \"keycode\": 27}, "
      "{\"kind\": \"key_up\", \"scancode\": 41, \"keycode\": 27}]}, "
      "{\"frame\": 5, \"events\": [{\"kind\": \"pointer_move\", \"x\": 320, \"y\": 300}]}")
    # Choose a player, unlock the book, turn both ways and start the chapter. A key closes
    # its aims, the next opens Game Information, and the battle menu leaves for the main menu.
    oa_kingdoms_input_check(menu-adventure 13 04d93f8adc15284b99ac54d33997b578c85fecf1658f5ff6de2e2c9c4f0485ab HEADLESS
      OUTPUT
        "Opened campaign choice.\n"
        "Chapter takmission01_mt\n"
        "Chapter takmission02_mt\n"
        "Chapter takmission01_mt\n"
        "Campaign movie Movies\\ARAMON.bik: skipped\n"
        "LoadScreen\n"
        "Aims at 1,46 opened at tick 0.\n"
        "Aims closed at tick 0.\n"
        "Game information page gameinfobriefing of takmission01_mt\n"
        "Game information closed\n"
        "Chapter takmission01_mt\n"
        "OA screen mainmenu1\n"
      STEPS
        "{\"frame\": 2, \"events\": [{\"kind\": \"pointer_move\", \"x\": 320, \"y\": 300}, {\"kind\": \"button_down\"}, {\"kind\": \"button_up\"}]}, "
        "{\"frame\": 3, \"events\": [{\"kind\": \"key_down\", \"scancode\": 4, \"keycode\": 97}, {\"kind\": \"key_up\", \"scancode\": 4, \"keycode\": 97}]}, "
        "{\"frame\": 4, \"events\": [{\"kind\": \"pointer_move\", \"x\": 500, \"y\": 375}, {\"kind\": \"button_down\"}, {\"kind\": \"button_up\"}, "
        "{\"kind\": \"key_down\", \"scancode\": 26, \"keycode\": 119}, {\"kind\": \"key_up\", \"scancode\": 26, \"keycode\": 119}, "
        "{\"kind\": \"key_down\", \"scancode\": 4, \"keycode\": 97}, {\"kind\": \"key_up\", \"scancode\": 4, \"keycode\": 97}, "
        "{\"kind\": \"key_down\", \"scancode\": 22, \"keycode\": 115}, {\"kind\": \"key_up\", \"scancode\": 22, \"keycode\": 115}, "
        "{\"kind\": \"key_down\", \"scancode\": 4, \"keycode\": 97}, {\"kind\": \"key_up\", \"scancode\": 4, \"keycode\": 97}, "
        "{\"kind\": \"key_down\", \"scancode\": 5, \"keycode\": 98}, {\"kind\": \"key_up\", \"scancode\": 5, \"keycode\": 98}, "
        "{\"kind\": \"key_down\", \"scancode\": 12, \"keycode\": 105}, {\"kind\": \"key_up\", \"scancode\": 12, \"keycode\": 105}]}, "
        "{\"frame\": 5, \"events\": [{\"kind\": \"pointer_move\", \"x\": 575, \"y\": 353}, {\"kind\": \"button_down\"}, {\"kind\": \"button_up\"}]}, "
        "{\"frame\": 6, \"events\": [{\"kind\": \"pointer_move\", \"x\": 54, \"y\": 350}, {\"kind\": \"button_down\"}, {\"kind\": \"button_up\"}]}, "
        "{\"frame\": 7, \"events\": [{\"kind\": \"pointer_move\", \"x\": 555, \"y\": 429}, {\"kind\": \"button_down\"}, {\"kind\": \"button_up\"}, "
        "{\"kind\": \"key_down\", \"scancode\": 41, \"keycode\": 27}, {\"kind\": \"key_up\", \"scancode\": 41, \"keycode\": 27}]}, "
        "{\"frame\": 9, \"events\": [{\"kind\": \"key_down\", \"scancode\": 59, \"keycode\": 1073741883}, {\"kind\": \"key_up\", \"scancode\": 59, \"keycode\": 1073741883}]}, "
        "{\"frame\": 10, \"events\": [{\"kind\": \"key_down\", \"scancode\": 59, \"keycode\": 1073741883}, {\"kind\": \"key_up\", \"scancode\": 59, \"keycode\": 1073741883}]}, "
        "{\"frame\": 11, \"events\": [{\"kind\": \"key_down\", \"scancode\": 41, \"keycode\": 27}, "
        "{\"kind\": \"key_up\", \"scancode\": 41, \"keycode\": 27}, "
        "{\"kind\": \"key_down\", \"scancode\": 58, \"keycode\": 1073741882}, "
        "{\"kind\": \"key_up\", \"scancode\": 58, \"keycode\": 1073741882}]}, "
        "{\"frame\": 12, \"events\": [{\"kind\": \"pointer_move\", \"x\": 256, \"y\": 204}, {\"kind\": \"button_down\"}, {\"kind\": \"button_up\"}, "
        "{\"kind\": \"pointer_move\", \"x\": 256, \"y\": 200}, {\"kind\": \"button_down\"}, {\"kind\": \"button_up\"}]}, "
        "{\"frame\": 13, \"events\": [{\"kind\": \"pointer_move\", \"x\": 1, \"y\": 0}]}")
    # Also run the route in process so that the app library is exercised on its own.
    add_test(NAME kingdoms-app-adventure-data COMMAND oa-kingdoms-app-data-test
      "${oa_kingdoms_checks}/menu-adventure.json")
    oa_kingdoms_game_data_tests(kingdoms-app-adventure-data)
    oa_kingdoms_input_check(menu-exit-click 10 absent
      OUTPUT "Exit was clicked: the game ends.\n"
      "The run ended after 2 of 10 frames: no snapshot is written.\n"
      STEPS "${oa_kingdoms_onto_exit}, {\"frame\": 2, \"events\": [{\"kind\": \"button_down\"}]}, "
      "{\"frame\": 3, \"events\": [{\"kind\": \"button_up\"}]}")
    oa_kingdoms_input_check(menu-exit-click-headless 10 e94eec71626d8b65c78b6a27f9ed72eebb0a574efd4766081803353284ce0cf1
      OUTPUT "Exit was clicked: the game ends.\n"
      STEPS "${oa_kingdoms_onto_exit}, {\"frame\": 2, \"events\": [{\"kind\": \"button_down\"}]}, "
      "{\"frame\": 3, \"events\": [{\"kind\": \"button_up\"}]}" HEADLESS)
    # An explicit game locks Play. A remembered one can actually switch.
    set(oa_kingdoms_switch_check ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_switch.py" $<TARGET_FILE:oa-game>)
    oa_add_kingdoms_native_check(native-kingdoms-settings ${oa_kingdoms_switch_check} --locked)
    if(TEST native-kingdoms-settings)
      set_tests_properties(native-kingdoms-settings PROPERTIES TIMEOUT 360)
      if(IS_DIRECTORY "${OA_GAME_DIR}")
        add_test(NAME native-games-kingdoms-switch COMMAND ${oa_kingdoms_switch_check})
        set_tests_properties(native-games-kingdoms-switch PROPERTIES TIMEOUT 360
          ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR};OA_KINGDOMS_DEMO_DIR=${oa_kingdoms_demo}")
        # Total Annihilation copied alone, with Kingdoms or from Kingdoms' Library has its expansions.
        foreach(way IN ITEMS alone both added)
          add_test(NAME native-games-expansions-${way} COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_added_expansions.py" $<TARGET_FILE:oa-game> ${way})
          set_tests_properties(native-games-expansions-${way} PROPERTIES TIMEOUT 360
            ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
        endforeach()
      endif()
    endif()
    foreach(check IN LISTS oa_kingdoms_menu_checks)
      if(TEST ${check})
        set_tests_properties(${check} PROPERTIES TIMEOUT 120)
      endif()
    endforeach()
  endif()
endif()
