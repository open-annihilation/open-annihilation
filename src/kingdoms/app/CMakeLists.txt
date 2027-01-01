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
  add_library(oa-kingdoms-app src/runtime.cpp src/runtime_access_draw.cpp src/extensions.cpp src/menu_controls.cpp
    src/menu_input.cpp src/input_script.cpp src/window.cpp src/window_events.cpp src/over_card.cpp
    src/player_screen.cpp
    src/library_offers.cpp src/runtime_game_surface.cpp src/screen_keys.cpp src/key_table.cpp
    src/classic_fonts.cpp src/runtime_fark.cpp src/runtime_photo.cpp src/runtime_photo_capture.cpp)
else()
  add_library(oa-kingdoms-app src/runtime.cpp src/runtime_access_draw_none.cpp src/extensions.cpp src/menu_controls.cpp
    src/menu_input.cpp src/input_script.cpp src/window_none.cpp
    src/runtime_game_surface_none.cpp src/runtime_fark_none.cpp src/runtime_photo_none.cpp
    src/runtime_brain_lab_none.cpp)
endif()
# The runtime's jobs, one file each, as the other game's runtime is split.
target_sources(oa-kingdoms-app PRIVATE src/runtime_startup.cpp src/runtime_present.cpp
  src/runtime_events.cpp src/runtime_campaign.cpp src/runtime_campaign_packs.cpp src/runtime_frontend_host.cpp
  src/runtime_skirmish_host.cpp src/runtime_skirmish_start.cpp src/runtime_match_menus.cpp
  src/runtime_installed_options.cpp src/menu_marks.cpp src/runtime_first_run.cpp src/runtime_screen_size.cpp
  src/runtime_notices.cpp src/runtime_lifecycle.cpp src/runtime_replay_index.cpp
  src/runtime_save_chooser.cpp
  src/runtime_endgame.cpp src/runtime_recordings.cpp src/runtime_netgame.cpp
  src/runtime_play_host.cpp src/runtime_touch.cpp src/runtime_pad.cpp src/runtime_language.cpp src/language_fonts.cpp src/text_report.cpp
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
  src/runtime_radar.cpp src/runtime_megamap.cpp src/runtime_whiteboard.cpp src/runtime_shared_views.cpp src/runtime_pointer_roles.cpp src/runtime_key_roles.cpp src/runtime_match_render.cpp
  src/runtime_order_overlays.cpp src/runtime_hud.cpp src/runtime_build_card.cpp src/runtime_messages.cpp
  src/runtime_console.cpp src/take_commands.cpp src/prebuilt_base.cpp src/runtime_saveload.cpp src/runtime_loading.cpp
  src/runtime_checks.cpp src/runtime_factory_controls.cpp src/runtime_build_tools.cpp
  src/runtime_pointer.cpp src/runtime_hotkeys.cpp
  src/runtime_camera.cpp src/runtime_bench.cpp src/runtime_live_bench.cpp
  src/runtime_match_view.cpp src/match_photo.cpp src/runtime_mutators.cpp src/wild_units.cpp src/runtime_frame_stats.cpp)
target_sources(oa-kingdoms-app PRIVATE src/recording_keyframes.cpp)
target_link_libraries(oa-kingdoms-app PRIVATE oa-session-keyframes oa-ui-megamap oa-ui-whiteboard
  oa-netgame-vote-reject oa-ui-build-card oa-ui-resource-figures oa-ui-unit-counters oa-ui-player-mutes oa-ui-team-rules)
# The performance statistics are written in the interface's own fonts.
target_link_libraries(oa-kingdoms-app PRIVATE oa-app-shell-frame-stats-text oa-ui-display-layout
  oa-ui-decoded)
target_sources(oa-kingdoms-app PRIVATE src/game_sound.cpp src/menu_panels.cpp src/lan.cpp src/campaign.cpp src/campaign_restore.cpp src/campaign_save.cpp src/cinema.cpp src/loading.cpp src/terrain.cpp src/match_terrain.cpp
  src/saved_units.cpp src/gauge_images.cpp src/seat_picture.cpp src/match_types.cpp src/match_motion.cpp src/match_trace.cpp
  src/leader_board.cpp src/widget_desk.cpp src/battle_message.cpp src/network_box.cpp src/diplomacy.cpp src/control_box.cpp src/unit_info_box.cpp src/match_display.cpp src/match_picture.cpp src/match_turned.cpp src/smooth_motion.cpp src/match_sea.cpp src/renderer_ladder.cpp src/match_walk.cpp src/match_keys.cpp src/map_features.cpp src/match_shroud.cpp src/match_radar.cpp)
target_sources(oa-kingdoms-app PRIVATE src/match_end.cpp
  src/brain_order.cpp src/brain_library.cpp src/brain_play.cpp src/brain_shadow.cpp src/classic_kingdoms.cpp src/pad_menus.cpp)

# The fingerprint of brains/classic-kingdoms, which has Classic's calls here.
set(oa_kingdoms_brains_generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(oa_classic_kingdoms_header
  "${oa_kingdoms_brains_generated}/classic_kingdoms_fingerprint.hpp")
file(GLOB_RECURSE oa_classic_kingdoms_tree CONFIGURE_DEPENDS
  "${PROJECT_SOURCE_DIR}/brains/classic-kingdoms/*")
add_custom_command(
  OUTPUT "${oa_classic_kingdoms_header}"
  COMMAND "${CMAKE_COMMAND}" -D "SOURCE_DIR=${PROJECT_SOURCE_DIR}/brains/classic-kingdoms"
          -D "OUTPUT=${oa_classic_kingdoms_header}" -D CONSTANT=classic_kingdoms_fingerprint
          -P "${PROJECT_SOURCE_DIR}/src/sim/brains/classic_fingerprint.cmake"
  DEPENDS "${PROJECT_SOURCE_DIR}/src/sim/brains/classic_fingerprint.cmake"
          ${oa_classic_kingdoms_tree}
  VERBATIM)
target_sources(oa-kingdoms-app PRIVATE "${oa_classic_kingdoms_header}")
target_include_directories(oa-kingdoms-app PRIVATE "${oa_kingdoms_brains_generated}")
add_library(oa::kingdoms::app ALIAS oa-kingdoms-app)
target_include_directories(oa-kingdoms-app PUBLIC include)

# Public headers of the Kingdoms app, linked by oa-kingdoms-app-extension so
# extensions reach oa/kingdoms/app/extension.hpp without linking oa-kingdoms-app.
add_library(oa-kingdoms-app-headers INTERFACE)
add_library(oa::kingdoms::app::headers ALIAS oa-kingdoms-app-headers)
target_include_directories(oa-kingdoms-app-headers INTERFACE include)
target_link_libraries(oa-kingdoms-app-headers INTERFACE oa-app-shell-includes oa-platform-preferences)
target_compile_features(oa-kingdoms-app-headers INTERFACE cxx_std_20)
target_link_libraries(oa-kingdoms-app
  PUBLIC oa-app-content-maps oa-platform-preferences oa-app-shell-extensions oa-platform-screen-reader oa-app-shell-game oa-ui-game-switch oa-app-shell-language-packs
    oa-app-battle-card oa-kingdoms-sim-brains oa-kingdoms-session-demo oa-data-mutators
    oa-app-mutators-memory oa-netgame-room-loadout oa-formats-hpi oa-formats-gui oa-kingdoms-ui-gui
    oa-kingdoms-ui-screens-skirmish oa-kingdoms-ui-screens-mainmenu oa-kingdoms-ui-text
    oa-kingdoms-ui-settings oa-kingdoms-ui-touch oa-kingdoms-present-model oa-kingdoms-present-scene
    oa-present-spoken-rules oa-present-shape-marks
    oa-kingdoms-media-video oa-kingdoms-ui-screens-options
  PRIVATE oa-formats-tsf oa-formats-jpeg oa-formats-png oa-platform-text-font oa-formats-flash3
    oa-platform-shims oa-options oa-ui-key-bindings oa-ui-settings
    oa-ui-game-picker oa-ui-engine-settings oa-ui-kit oa-kingdoms-ui-shell
    oa-kingdoms-present-output oa-kingdoms-present-surface oa-formats-gaf oa-formats-fnt
    oa-kingdoms-present-palette oa-present-drawing oa-present-picture-captions
    oa-kingdoms-present-blit oa-kingdoms-ui-screens-ingame-menus oa-ui-pad-controls
    oa-app-automation-input oa-formats-json oa-base-threads oa-platform-job-pool oa-kingdoms-core-ui
    oa-media-movie-surface oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-multiplayer
    oa-app-shell-user-folder oa-app-shell-web-address oa-app-shell-window-icon
    oa-platform-game-installs oa-app-shell-settings-store oa-app-shell-graphics-packs
    oa-app-shell-render-policy oa-kingdoms-ui-frontend oa-kingdoms-ui-frontend-players
    oa-kingdoms-netgame-lobby oa-formats-ota oa-formats-crt oa-formats-tnt oa::formats::tdf
    oa-kingdoms-ui-screens-loadsave oa-kingdoms-platform oa-kingdoms-data-campaign
    oa-kingdoms-data-languages oa-kingdoms-data-mods oa-kingdoms-ui-language oa-data-languages
    oa-kingdoms-data-campaign-runtime oa-data-campaign-file oa-kingdoms-data-persist oa-data-saves
    oa-data-mutator-library oa-data-key-library oa-data-input-actions oa-ui-brain-picker
    oa-ui-screen-registry oa-data-mod-profile oa-app-shell-battle-camera oa-app-shell-frame
    oa-app-shell-script-save oa-app-shell-frame-conversion oa-present-output
    oa-kingdoms-ui-screens-endgame oa-kingdoms-ui-screens-movies oa-audio-output
    oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-campaign oa-kingdoms-ui-ingame-menus
    oa-kingdoms-data-defs-ai oa-kingdoms-data-defs-canbuild oa-kingdoms-data-defs-movement
    oa-kingdoms-present-terrain oa-kingdoms-present-terrain-cache oa-present-gpu-world
    oa-present-model-binding oa-app-shell-picture-replacements oa-present-materials
    oa-app-package-install oa-formats-graphics-pack oa-formats-palette-sets
    oa-kingdoms-data-defs-sides oa-kingdoms-data-defs-misc oa-base-rand15
    oa-kingdoms-data-defs-units oa-kingdoms-data-content-digest oa-kingdoms-data-defs-features
    oa-kingdoms-sim-core oa-kingdoms-ui-hud oa-kingdoms-ui-screens-hud oa-kingdoms-ui-console
    oa-kingdoms-data-defs-sounds oa-kingdoms-audio-music oa-kingdoms-present-effects
    oa-kingdoms-data-defs-effects oa-kingdoms-audio-sound oa::sim::ai_shared
    oa::sim::particles_shared oa-base-geometry oa-base-game-math oa-kingdoms-sim-health
    oa-base-text oa-kingdoms-sim-orders oa-kingdoms-sim-movement oa-kingdoms-present-view
    oa-kingdoms-sim-combat oa-kingdoms-sim-script oa-kingdoms-sim-map oa-kingdoms-sim-scenario
    oa-kingdoms-sim-economy oa-kingdoms-netgame-records oa-kingdoms-netgame-launch
    oa-kingdoms-netgame-match-status oa-netgame-match-records oa-kingdoms-netgame-control
    oa-kingdoms-netgame-session oa-netgame-socket oa-netgame-recorder-commands
    oa-kingdoms-netgame-transport oa-kingdoms-session-recording oa-kingdoms-session-recorder
    oa-data-replays oa-kingdoms-core-net oa-kingdoms-sim-ai oa::data::mission_bind oa-base-fnv1a
    oa-base-sha256 oa-base-bytes oa-sim-trace-stream oa-kingdoms-sim-features-placement
    oa-kingdoms-present-core oa-sim-occupancy-shared oa-sim-sight oa-sim-feature-lists
    oa-kingdoms-sim-visibility oa-kingdoms-sim-spells oa-data-limits oa-app-brain-match
    oa-app-brain-package oa-sim-brains oa-sim-structure-gifts oa-sim-unit-events oa-data-brain-library oa-formats-oamut oa-ui-first-run
    oa-app-content oa-data-map-pack oa-app-update oa-app-replay-index-shared
    oa-sim-factory-controls oa-ui-placement-tools oa-kingdoms-sim-construction)
if(OA_BUILD_PLATFORM)
  set_property(SOURCE src/runtime_replay_index.cpp APPEND PROPERTY COMPILE_DEFINITIONS
    "OA_PROCESS_SPAWNING=${oa_OA_PROCESS_SPAWNING_value}")
  target_sources(oa-kingdoms-app PRIVATE src/score.cpp src/runtime_setup_pickers.cpp
    src/runtime_map_browser.cpp src/runtime_map_picture.cpp src/runtime_brain_lab.cpp
    src/runtime_brain_lab_units.cpp)
  target_link_libraries(oa-kingdoms-app PRIVATE oa-app-brain-lab oa-app-brain-lab-desk)
  target_compile_definitions(oa-kingdoms-app PRIVATE OA_KINGDOMS_AUDIO)
  target_link_libraries(oa-kingdoms-app PRIVATE oa-audio-sdl oa-kingdoms-data-defs-misc
    oa-present-card-scene oa-present-card-executor oa-base-float-precision
    oa-app-shell-render-host oa-app-shell-card-picture oa-ui-engine-settings oa-app-shell-folder-open oa-app-shell-web-link oa-app-shell-user-folder
    oa-platform-display-modes-sdl oa-platform-render-probe oa-app-automation-device-events oa-app-automation-endpoint oa-platform-screen-reader
    oa-app-shell-window-surface oa-app-shell-screen oa-app-shell-game-window oa-app-shell-acceleration oa-app-startup-windows oa-ui-paint oa-ui-kit
    oa-app-shell-capture oa-app-shell-hardware-cursor oa-app-shell-game-surface oa-app-shell-settings-services oa-app-shell-window-services
    oa-app-shell-package-session oa-ui-oa-layer oa-ui-library oa-ui-map-browser
    oa-ui-replay-viewer oa-ui-replay-shelf oa-app-content-replays oa-ui-display-layout oa-ui-touch-hud SDL3::SDL3)
endif()
if(OA_BUILD_PLATFORM)
  # Its own call, so the platform list above can take another ticket's libraries.
  target_link_libraries(oa-kingdoms-app PRIVATE oa-app-photo)
endif()
target_compile_features(oa-kingdoms-app PUBLIC cxx_std_20)
target_compile_definitions(oa-kingdoms-app PRIVATE
  "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\""
  "OA_ENGINE_VERSION_LABEL=\"${OA_VERSION_LABEL}\"")
if(TARGET oa-app-engine-build)
  add_dependencies(oa-kingdoms-app oa-app-engine-build)
  target_include_directories(oa-kingdoms-app PRIVATE "${oa_engine_build_dir}")
endif()
oa_add_game_start(kingdoms LIBRARY oa-kingdoms-app
  START oa::kingdoms::app::start_program HEADER oa/kingdoms/app/start.hpp
  UNIT_LIMITS oa::kingdoms::app::unit_limits
  HOOKS oa::app::game_files::kingdoms_start_hooks HOOKS_LIBRARY oa-app-game-files-kingdoms
  HOOKS_HEADER oa/app/game_files/kingdoms_start.hpp)

if(BUILD_TESTING)
  # A program whose name a loop below puts together stays plain CMake: it
  # cannot take the name of its test, as oa_add_module_test() would give it.

  oa_add_module_test(kingdoms-app-map-side tests/map_side_test.cpp
    PRIVATE oa-kingdoms-app oa-data-limits oa-kingdoms-sim-scenario
      oa-kingdoms-sim-features-placement oa-kingdoms-present-core oa-formats-tnt
      oa-kingdoms-data-defs-features oa-test-support)
  target_include_directories(oa-kingdoms-app-map-side-test PRIVATE src)

  oa_add_module_test(kingdoms-map-bits tests/map_bits_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-netgame-records oa-kingdoms-sim-scenario
      oa-kingdoms-sim-features-placement oa-kingdoms-present-core oa-formats-tnt
      oa-kingdoms-data-defs-features oa-test-support oa-options)
  target_include_directories(oa-kingdoms-map-bits-test PRIVATE src)

  oa_add_module_test(kingdoms-app-saved-units tests/saved_units_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-data-persist oa-kingdoms-sim-core oa-kingdoms-sim-ai
      oa-kingdoms-sim-orders oa-kingdoms-sim-script oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-saved-units-test PRIVATE src)
  oa_add_module_test(kingdoms-app-campaign-save tests/campaign_save_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-data-persist oa-kingdoms-sim-features-placement
      oa-kingdoms-ui-hud oa-data-mission-bind oa-data-saves oa-app-shell-script-save
      oa-kingdoms-sim-script oa-kingdoms-sim-scenario oa-kingdoms-sim-core oa-kingdoms-sim-ai
      oa-kingdoms-sim-orders oa-kingdoms-sim-combat oa-kingdoms-present-view
      oa-kingdoms-sim-movement oa-kingdoms-ui-ingame-menus oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-campaign-save-test PRIVATE src)
  oa_add_module_test(kingdoms-app-mutator-save tests/mutator_save_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-data-persist oa-kingdoms-sim-features-placement
      oa-kingdoms-ui-hud oa-data-mission-bind oa-data-saves oa-kingdoms-sim-scenario
      oa-kingdoms-sim-core oa-kingdoms-present-view oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-mutator-save-test PRIVATE src)
  oa_add_module_test(kingdoms-app-match-mutators-data tests/match_mutators_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-frontend oa-kingdoms-ui-gui
      oa-kingdoms-ui-screens-campaign oa-kingdoms-ui-screens-loadsave
      oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-screens-options
      oa-kingdoms-ui-screens-ingame-menus oa-kingdoms-ui-screens-dialogs
      oa-kingdoms-ui-screens-movies oa-kingdoms-ui-shell oa-kingdoms-data-campaign
      oa-data-campaign-file oa-kingdoms-sim-scenario oa-kingdoms-sim-ai oa-kingdoms-sim-map
      oa-kingdoms-data-persist oa-data-save-bank oa-data-mutators oa-data-saves oa-formats-gui
      oa-formats-hpi oa-formats-ota oa-formats-tnt oa-audio-output oa-app-automation-input
      oa-ui-key-bindings oa-ui-first-run oa-ui-settings oa-platform-display-modes oa-platform-shims
      oa-platform-preferences oa-kingdoms-present-surface oa-base-bytes oa-test-support
      oa-test-game-data oa-options)
  target_include_directories(oa-kingdoms-app-match-mutators-data-test PRIVATE src)
  oa_kingdoms_game_data_tests(kingdoms-app-match-mutators-data)
  set_tests_properties(kingdoms-app-match-mutators-data PROPERTIES TIMEOUT 900)
  set_property(TEST kingdoms-app-match-mutators-data APPEND PROPERTY ENVIRONMENT
    "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")

  oa_add_module_test(kingdoms-app-brain-order tests/brain_order_queue_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-sim-orders oa-kingdoms-core-game oa-kingdoms-core-unit
      oa-test-support oa-options)
  oa_add_module_test(kingdoms-app-brain-play tests/brain_play_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-sim-orders oa-kingdoms-core-game oa-kingdoms-core-unit
      oa-base-sha256 oa-test-support oa-options)

  # The publish helpers are header-only. This test compiles them; the played
  # brain test stays in the shared module and does not include a game header.
  oa_add_module_test(kingdoms-app-brain-publish tests/brain_publish_test.cpp
    PRIVATE oa-sim-brains oa-kingdoms-core-game oa-kingdoms-core-unit oa-kingdoms-core-combat
      oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-brain-publish-test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include")

  oa_add_module_test(kingdoms-app-campaign-restore tests/campaign_restore_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-data-persist oa-kingdoms-present-view
      oa-kingdoms-sim-features-placement oa-kingdoms-platform oa-kingdoms-sim-scenario
      oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-campaign-restore-test PRIVATE src)
  oa_add_module_test(kingdoms-app-match-types-data tests/match_types_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-data-defs-canbuild oa-kingdoms-present-model
      oa-kingdoms-sim-script oa-formats-hpi oa-test-support oa-test-game-data oa-options)
  target_include_directories(oa-kingdoms-app-match-types-data-test PRIVATE src)
  oa_kingdoms_game_data_tests(kingdoms-app-match-types-data)

  oa_add_module_test(kingdoms-app-picture-pace tests/picture_pace_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-hud oa-kingdoms-present-model oa-kingdoms-media-video
      oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-picture-pace-test PRIVATE src)
  oa_add_module_test(kingdoms-app-match-motion tests/match_motion_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-platform oa-formats-ota oa-formats-tnt
      oa-kingdoms-ui-frontend oa-kingdoms-sim-scenario oa-kingdoms-sim-core oa-kingdoms-sim-ai
      oa-kingdoms-sim-orders oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-match-motion-test PRIVATE src)
  oa_add_module_test(kingdoms-app-flying-repair tests/flying_repair_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-present-model oa-test-support oa-options)
  # The battle's own header includes every module the game library links.
  target_include_directories(oa-kingdoms-app-flying-repair-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  oa_add_module_test(kingdoms-app-order-hacks tests/order_hacks_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-present-model oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-order-hacks-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  oa_add_module_test(kingdoms-app-display-clock tests/display_clock_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-present-model oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-display-clock-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  oa_add_module_test(kingdoms-app-viewed-poses tests/viewed_poses_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-present-model oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-viewed-poses-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  oa_add_module_test(kingdoms-app-undrawn-battle tests/undrawn_battle_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-present-effects oa-kingdoms-sim-combat
      oa-kingdoms-sim-features-placement oa-base-game-math oa-kingdoms-present-model
      oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-undrawn-battle-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  oa_add_module_test(kingdoms-app-mission-players tests/mission_players_test.cpp
    PRIVATE oa-kingdoms-app oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-mission-players-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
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
  oa_add_module_test(kingdoms-app-match-trace tests/match_trace_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-sim-combat oa-base-bytes oa-sim-trace-stream
      oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-match-trace-test PRIVATE src)
  oa_add_module_test(kingdoms-app-seat tests/prepare_seat_test.cpp
    PRIVATE oa-kingdoms-netgame-lobby oa-kingdoms-netgame-transport oa-kingdoms-core-net
      oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-seat-test PRIVATE src)
  oa_add_module_test(kingdoms-app-loading tests/loading_test.cpp
    PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-loading-test PRIVATE src)
  add_executable(oa-kingdoms-app-capture-test tests/capture_room_test.cpp)
  target_include_directories(oa-kingdoms-app-capture-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-capture-test PRIVATE
    oa-kingdoms-app oa-kingdoms-media-video oa-kingdoms-netgame-lobby oa-netgame
    oa-kingdoms-session-recording-test-capture oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-ui-multiplayer-capture COMMAND oa-kingdoms-app-capture-test)
  oa_kingdoms_corpus_tests(kingdoms-ui-multiplayer-capture)
  oa_add_module_test(kingdoms-app-playback tests/playback_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-session-demo oa-kingdoms-session-recording-test-capture
      oa-kingdoms-platform oa-kingdoms-ui-frontend oa-kingdoms-sim-combat oa-kingdoms-sim-core
      oa-kingdoms-sim-scenario oa-kingdoms-netgame-match-status oa-formats-ota oa-formats-tnt
      oa-test-game-data oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-playback-test PRIVATE src)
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
  oa_add_module_test(kingdoms-room-chat tests/room_chat_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-app-multiplayer-fixture oa-kingdoms-netgame-lobby
      oa-netgame oa-kingdoms-session-recording-test-capture oa-kingdoms-platform
      oa-kingdoms-ui-screens-loadsave oa-kingdoms-ui-screens-multiplayer
      oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-ingame-menus
      oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-movies oa-kingdoms-ui-shell
      oa-kingdoms-ui-frontend oa-kingdoms-present-surface oa-kingdoms-sim-scenario
      oa-kingdoms-data-campaign oa-data-campaign-file oa-app-automation-input oa-audio-output
      oa-ui-key-bindings oa-ui-first-run oa-ui-settings oa-ui-kit oa-formats-gui oa-formats-hpi
      oa-formats-ota oa-formats-tnt oa-platform-display-modes oa-platform-shims
      oa-platform-preferences oa-base-bytes oa-test-game-data oa-test-support oa-options)
  target_include_directories(oa-kingdoms-room-chat-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  if(OA_BUILD_PLATFORM)
    target_link_libraries(oa-kingdoms-room-chat-test PRIVATE
      oa-app-shell-render-host oa-app-render-pattern oa-app-shell-web-address)
    target_compile_definitions(oa-kingdoms-room-chat-test PRIVATE OA_TEST_WEB_LINKS)
  endif()
  oa_kingdoms_corpus_tests(kingdoms-room-chat)
  oa_add_module_test(kingdoms-room-team-password tests/room_team_password_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-app-multiplayer-fixture oa-kingdoms-netgame-lobby
      oa-kingdoms-netgame-session oa-netgame oa-kingdoms-session-recorder
      oa-kingdoms-session-recording-test-capture oa-kingdoms-platform oa-kingdoms-data-languages
      oa-kingdoms-ui-multiplayer oa-kingdoms-ui-screens-loadsave oa-kingdoms-ui-screens-multiplayer
      oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-ingame-menus
      oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-movies oa-kingdoms-ui-shell
      oa-kingdoms-ui-frontend oa-kingdoms-present-surface oa-kingdoms-sim-scenario
      oa-kingdoms-data-campaign oa-data-campaign-file oa-app-automation-input oa-audio-output
      oa-ui-key-bindings oa-ui-first-run oa-ui-settings oa-ui-kit oa-formats-gui oa-formats-hpi
      oa-formats-ota oa-formats-tnt oa-platform-display-modes oa-platform-shims
      oa-platform-preferences oa-base-bytes oa-test-game-data oa-test-support oa-options)
  target_include_directories(oa-kingdoms-room-team-password-test PRIVATE src)
  target_link_libraries(oa-kingdoms-room-team-password-test PRIVATE oa-ui-map-previews)
  if(OA_BUILD_PLATFORM)
    target_link_libraries(oa-kingdoms-room-team-password-test PRIVATE
      oa-app-shell-render-host oa-app-render-pattern)
  endif()
  oa_kingdoms_corpus_tests(kingdoms-room-team-password)
  oa_kingdoms_game_data_tests(kingdoms-room-team-password)
  add_test(NAME kingdoms-room-recording COMMAND oa-kingdoms-room-team-password-test recording)
  add_test(NAME kingdoms-room-recording-off COMMAND oa-kingdoms-room-team-password-test recording-off)
  add_test(NAME kingdoms-room-recording-named
    COMMAND oa-kingdoms-room-team-password-test recording-named)
  add_test(NAME kingdoms-room-recording-battle
    COMMAND oa-kingdoms-room-team-password-test recording-battle)
  foreach(oa_recording_test kingdoms-room-recording kingdoms-room-recording-off
          kingdoms-room-recording-named kingdoms-room-recording-battle)
    oa_kingdoms_game_data_tests(${oa_recording_test})
  endforeach()
  # Four rooms on four loopback addresses settle one battle room. Rooms run only on Linux.
  oa_add_module_test(kingdoms-app-lan-room tests/lan_room_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-media-video oa-kingdoms-netgame-launch
      oa-kingdoms-session-recording oa-test-game-data oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-lan-room-test PRIVATE src)
  set_tests_properties(kingdoms-app-lan-room PROPERTIES
    TIMEOUT 180 SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
  oa_add_module_test(kingdoms-app-launch-rules tests/launch_rules_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-media-video oa-kingdoms-netgame-launch
      oa-kingdoms-ui-multiplayer oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-launch-rules-test PRIVATE src)
  add_executable(oa-kingdoms-app-lan-control-test tests/lan_control_test.cpp)
  target_include_directories(oa-kingdoms-app-lan-control-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_link_libraries(oa-kingdoms-app-lan-control-test PRIVATE oa-kingdoms-app
    oa-kingdoms-data-content-digest oa-kingdoms-media-video oa-kingdoms-netgame-control oa-kingdoms-netgame-records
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
  add_test(NAME kingdoms-app-lan-speed-data COMMAND oa-kingdoms-app-lan-control-test --speed)
  add_test(NAME kingdoms-app-lan-hostile COMMAND oa-kingdoms-app-lan-control-test --hostile)
  add_test(NAME kingdoms-app-lan-silent COMMAND oa-kingdoms-app-lan-control-test --hostile silent)
  add_test(NAME kingdoms-app-lan-hostile-data
    COMMAND oa-kingdoms-app-lan-control-test --hostile battle)
  add_test(NAME kingdoms-app-lan-numbers-data
    COMMAND oa-kingdoms-app-lan-control-test --hostile numbers)
  oa_kingdoms_game_data_tests(kingdoms-app-lan-hostile-data kingdoms-app-lan-numbers-data)
  set_tests_properties(kingdoms-app-lan-hostile kingdoms-app-lan-silent kingdoms-app-lan-hostile-data
    PROPERTIES TIMEOUT 180)
  set_tests_properties(kingdoms-app-lan-numbers-data PROPERTIES TIMEOUT 400)
  add_test(NAME kingdoms-app-lan-loading COMMAND oa-kingdoms-app-lan-control-test --loading)
  set_property(TEST kingdoms-app-lan-hostile kingdoms-app-lan-silent kingdoms-app-lan-loading
    PROPERTY SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
  oa_kingdoms_game_data_tests(kingdoms-app-lan-control-data kingdoms-app-lan-battle-data
    kingdoms-app-lan-fixed-data kingdoms-app-lan-speed-data)
  oa_kingdoms_corpus_tests(kingdoms-app-lan-control-data)
  set_tests_properties(kingdoms-app-lan-control-data kingdoms-app-lan-battle-data
    kingdoms-app-lan-fixed-data kingdoms-app-lan-speed-data kingdoms-app-lan-loading
    PROPERTIES TIMEOUT 180)
  oa_add_module_test(kingdoms-app-match-radar tests/match_radar_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-hud oa-kingdoms-sim-scenario
      oa-kingdoms-sim-features-placement oa-kingdoms-data-defs-features oa-kingdoms-present-core
      oa-base-bytes oa-formats-gaf oa-formats-tnt oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-match-radar-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)

  oa_add_module_test(kingdoms-app-match-keys tests/match_keys_test.cpp
    PRIVATE oa-kingdoms-app oa-ui-key-bindings oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-match-keys-test PRIVATE src)

  oa_add_module_test(kingdoms-app-battle-keys tests/battle_keys_test.cpp
    PRIVATE oa-kingdoms-app oa-ui-display-layout oa-ui-engine-settings oa-ui-library oa-ui-mutator-picker
      oa-ui-brain-picker oa-ui-screen-registry oa-ui-key-bindings oa-ui-key-editor
      oa-data-input-actions oa-kingdoms-ui-console oa-kingdoms-ui-screens-options oa-formats-hpi
      oa-test-game-data oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-battle-keys-test PRIVATE src)
  add_test(NAME kingdoms-app-battle-keys-data
    COMMAND oa-kingdoms-app-battle-keys-test --installed)
  oa_kingdoms_game_data_tests(kingdoms-app-battle-keys-data)

  if(OA_BUILD_PLATFORM)
    # The key editor's table: what it is given of Keys.tdf, and what a save writes there.
    oa_add_module_test(kingdoms-app-key-table tests/key_table_test.cpp
      PRIVATE oa-kingdoms-app oa-ui-key-editor oa-ui-key-bindings oa-kingdoms-data-defs-misc
        oa-kingdoms-ui-console oa-formats-hpi oa-test-game-data oa-test-support oa-options)
    target_include_directories(oa-kingdoms-app-key-table-test PRIVATE src)
    add_test(NAME kingdoms-app-key-table-data COMMAND oa-kingdoms-app-key-table-test --installed)
    oa_kingdoms_game_data_tests(kingdoms-app-key-table-data)
  endif()

  oa_add_module_test(kingdoms-app-match-walk tests/match_walk_test.cpp
    PRIVATE oa-kingdoms-app oa-ui-key-bindings oa-kingdoms-data-defs-units
      oa-kingdoms-data-defs-effects oa-kingdoms-sim-scenario oa-kingdoms-sim-core
      oa-kingdoms-sim-script oa-kingdoms-sim-health oa-kingdoms-sim-features-placement
      oa-kingdoms-sim-combat oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-match-walk-test PRIVATE src)

  oa_add_module_test(kingdoms-app-match-display tests/display_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-hud oa-kingdoms-sim-scenario
      oa-kingdoms-sim-features-placement oa-kingdoms-data-defs-features oa-kingdoms-present-core
      oa-kingdoms-present-effects oa-base-bytes oa-formats-gaf oa-formats-tnt oa-test-support
      oa-options)
  target_include_directories(oa-kingdoms-app-match-display-test PRIVATE src)

  if(OA_BUILD_PLATFORM)
    oa_add_module_test(kingdoms-app-renderer-ladder tests/renderer_ladder_test.cpp
      src/renderer_ladder.cpp
      PRIVATE oa-kingdoms-present-scene oa-kingdoms-sim-visibility oa-kingdoms-present-core
        oa-present-card-scene-test-card oa-test-support oa-options)
    target_include_directories(oa-kingdoms-app-renderer-ladder-test PRIVATE src)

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

    # An aircraft's shadow in the shared drawer, off until Kingdoms chooses it.
    oa_add_module_test(kingdoms-app-unit-shadows tests/unit_shadows_test.cpp
      PRIVATE oa-app-renderer-live oa-ui-engine-settings oa-test-support oa-options)

    # An explosion's flash in the shared drawer, the white mix until Kingdoms
    # chooses half of it.
    oa_add_module_test(kingdoms-app-explosion-flash tests/explosion_flash_test.cpp
      PRIVATE oa-app-renderer-live oa-ui-engine-settings oa-test-support oa-options)
    target_include_directories(oa-kingdoms-app-explosion-flash-test PRIVATE src)

    # Coloured weapon lighting on the card, off until Kingdoms raises it. The
    # colour is the brightness-weighted mean of the effect picture.
    oa_add_module_test(kingdoms-app-weapon-lighting tests/weapon_lighting_test.cpp
      PRIVATE oa-app-renderer-live oa-app-renderer-effects oa-ui-engine-settings
        oa-test-support oa-options)

    # Smooth fog softens a sight edge across about a cell, as the turned
    # picture does. Classic, the default, leaves the hard edge.
    oa_add_module_test(kingdoms-app-fog-of-war tests/fog_of_war_test.cpp
      PRIVATE oa-app-renderer-live oa-ui-engine-settings oa-test-support oa-options)

    # Heat distortion shimmers the effect picture and moves with the battle.
    # 0%, the default, does not.
    oa_add_module_test(kingdoms-app-heat-distortion tests/heat_distortion_test.cpp
      PRIVATE oa-app-renderer-live oa-app-renderer-effects oa-ui-engine-settings
        oa-test-support oa-options)

    # Far units stay rendered until Kingdoms chooses dots. Past After zoom a
    # seen unit is one marker of its owner and has no model.
    oa_add_module_test(kingdoms-app-far-units tests/far_units_test.cpp
      PRIVATE oa-app-shell-includes oa-present-live-camera oa-present-scene
        oa-ui-engine-settings oa-test-support oa-options)
    target_include_directories(oa-kingdoms-app-far-units-test PRIVATE src)

    # The packed frame over the card's picture, of which only the changed rows
    # are sent again.
    oa_add_module_test(kingdoms-app-over-card tests/over_card_test.cpp src/over_card.cpp
      PRIVATE oa-app-battle-card oa-app-shell-render-host oa-app-shell-frame-conversion
        oa-kingdoms-present-output oa-kingdoms-present-surface oa-ui-engine-settings
        oa-test-support oa-options SDL3::SDL3)
    target_include_directories(oa-kingdoms-app-over-card-test PRIVATE src)

    # A chosen graphics row draws the live picture from above. Kingdoms'
    # defaults leave that view to the card scene.
    oa_add_module_test(kingdoms-app-usual-view tests/usual_view_test.cpp
      PRIVATE oa-app-shell-includes oa-present-live-camera oa-ui-engine-settings
        oa-test-support oa-options)

    # The four water rows on the shared Full 3D picture.
    if(TARGET oa-app-renderer-live)
      add_executable(oa-kingdoms-app-water-picture-test tests/water_picture_test.cpp
        src/match_sea.cpp)
      target_include_directories(oa-kingdoms-app-water-picture-test PRIVATE src)
      target_link_libraries(oa-kingdoms-app-water-picture-test PRIVATE
        oa-app-renderer-live oa-present-scene oa-formats-objects3d oa-formats-tnt
        oa-formats-gaf oa-formats-hpi oa-kingdoms-present-scene oa-kingdoms-present-terrain
        oa-test-game-data oa-test-support oa-options)
      add_test(NAME kingdoms-app-water-picture COMMAND oa-kingdoms-app-water-picture-test)
      set_tests_properties(kingdoms-app-water-picture PROPERTIES TIMEOUT 60)
      oa_add_kingdoms_game_data_test(kingdoms-app-water-ground-data
        oa-kingdoms-app-water-picture-test --ground)
      set_tests_properties(kingdoms-app-water-ground-data PROPERTIES TIMEOUT 180)
    endif()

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
      oa-base-text oa-formats-cob oa-formats-gltf oa-formats-zip oa-platform-shims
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
  add_executable(oa-kingdoms-app-classic-kingdoms-test tests/classic_kingdoms_test.cpp)
  add_executable(oa-kingdoms-app-brain-library-test tests/brain_library_test.cpp)
  foreach(oa_menu_play_test resume-match battle-boxes battle-panel connection-boxes menu-answers
      help-lines chapter-small-map classic-kingdoms brain-library)
    target_include_directories(oa-kingdoms-app-${oa_menu_play_test}-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-app-${oa_menu_play_test}-test PRIVATE
      ${oa_kingdoms_menu_play_libraries})
  endforeach()
  oa_copy_text_fonts(oa-kingdoms-app-battle-boxes-test
    "$<TARGET_FILE_DIR:oa-kingdoms-app-battle-boxes-test>")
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
  # Every call that only Kingdoms has for its brains, against a battle's records.
  add_test(NAME kingdoms-app-brain-library-data COMMAND oa-kingdoms-app-brain-library-test)
  oa_kingdoms_game_data_tests(kingdoms-app-brain-library-data)
  # Classic Kingdoms beside the built-in player, case by case.
  add_test(NAME kingdoms-app-classic-kingdoms-data COMMAND oa-kingdoms-app-classic-kingdoms-test
    "${PROJECT_SOURCE_DIR}/brains/classic-kingdoms")
  oa_kingdoms_game_data_tests(kingdoms-app-classic-kingdoms-data)
  set_tests_properties(kingdoms-app-classic-kingdoms-data PROPERTIES TIMEOUT 900)
  add_test(NAME kingdoms-app-resume-match-data COMMAND oa-kingdoms-app-resume-match-test)
  oa_kingdoms_game_data_tests(kingdoms-app-resume-match-data)
  set_tests_properties(kingdoms-app-resume-match-data PROPERTIES TIMEOUT 900)

  oa_add_module_test(kingdoms-app-match-shroud tests/match_shroud_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-sim-visibility oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-match-shroud-test PRIVATE src)

  oa_add_module_test(kingdoms-app-match-turned tests/match_turned_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-sim-visibility oa-kingdoms-present-effects
      oa-kingdoms-present-view oa-kingdoms-ui-hud oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-match-turned-test PRIVATE src)

  oa_add_module_test(kingdoms-app-smooth-motion tests/smooth_motion_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-hud oa-kingdoms-sim-scenario
      oa-kingdoms-sim-features-placement oa-kingdoms-data-defs-features
      oa-kingdoms-present-core oa-kingdoms-present-effects oa-base-bytes
      oa-formats-gaf oa-formats-tnt oa-present-model-pipeline oa-test-support
      oa-options)
  target_include_directories(oa-kingdoms-app-smooth-motion-test PRIVATE src)

  oa_add_module_test(kingdoms-app-map-features tests/map_features_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-sim-scenario oa-kingdoms-sim-features-placement
      oa-kingdoms-data-defs-features oa-formats-tnt oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-map-features-test PRIVATE src)

  oa_add_module_test(kingdoms-app-seat-picture tests/seat_picture_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-sim-economy oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-seat-picture-test PRIVATE src)

  oa_add_module_test(kingdoms-app-match-terrain tests/match_terrain_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-hud oa-formats-gaf oa-kingdoms-sim-scenario
      oa-kingdoms-sim-features-placement oa-kingdoms-present-core oa-formats-tnt
      oa-kingdoms-data-defs-features oa-test-support oa-options)
  target_include_directories(oa-kingdoms-app-match-terrain-test PRIVATE src)

  # The renderer host's start-up test draws a known pattern whose processor
  # picture the program links (oa-app-render-pattern); a test links it too.
  set(oa_kingdoms_app_test_pattern)
  if(OA_BUILD_PLATFORM)
    set(oa_kingdoms_app_test_pattern oa-app-shell-render-host oa-app-render-pattern)
    target_link_libraries(oa-kingdoms-app-resume-match-test PRIVATE ${oa_kingdoms_app_test_pattern})
    target_link_libraries(oa-kingdoms-app-help-lines-test PRIVATE ${oa_kingdoms_app_test_pattern})
    # check_match shares a file with the runtime's start, which reaches the
    # window, so a test that reaches the battle or its terrain links it as well.
    foreach(oa_battle_test map-side match-radar match-motion flying-repair order-hacks display-clock viewed-poses undrawn-battle cast-ring model-colours mission-players owner-stream-flyer mirror-stop capture playback
        lan-room launch-rules lan-control match-display battle-picture battle-boxes battle-panel connection-boxes menu-answers chapter-small-map card-models enhanced-models match-turned smooth-motion
        classic-kingdoms brain-library)
      target_link_libraries(oa-kingdoms-app-${oa_battle_test}-test PRIVATE
        ${oa_kingdoms_app_test_pattern})
    endforeach()
    oa_add_module_test(kingdoms-app-keyboard-change-data tests/keyboard_change_test.cpp
      PRIVATE ${oa_kingdoms_menu_play_libraries} ${oa_kingdoms_app_test_pattern} SDL3::SDL3)
    target_include_directories(oa-kingdoms-app-keyboard-change-data-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    oa_kingdoms_game_data_tests(kingdoms-app-keyboard-change-data)
    set_tests_properties(kingdoms-app-keyboard-change-data PROPERTIES
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
    oa_add_module_test(kingdoms-app-live-play-data tests/live_play_test.cpp
      PRIVATE ${oa_kingdoms_menu_play_libraries} ${oa_kingdoms_app_test_pattern}
        oa-app-automation-input SDL3::SDL3)
    target_include_directories(oa-kingdoms-app-live-play-data-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    oa_kingdoms_game_data_tests(kingdoms-app-live-play-data)
    set_tests_properties(kingdoms-app-live-play-data PROPERTIES
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
    # An installed campaign from its first page to its closing words.
    oa_add_module_test(kingdoms-app-campaign-pack-data tests/campaign_pack_test.cpp
      PRIVATE ${oa_kingdoms_menu_play_libraries} ${oa_kingdoms_app_test_pattern}
        oa-data-map-pack oa-kingdoms-sim-combat)
    target_include_directories(oa-kingdoms-app-campaign-pack-data-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    oa_kingdoms_game_data_tests(kingdoms-app-campaign-pack-data)
    set_tests_properties(kingdoms-app-campaign-pack-data PROPERTIES TIMEOUT 300
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
    oa_add_module_test(kingdoms-app-menu-sounds-data tests/menu_sounds_test.cpp
      PRIVATE ${oa_kingdoms_menu_play_libraries} oa-kingdoms-app-multiplayer-fixture
        ${oa_kingdoms_app_test_pattern} oa-kingdoms-ui-screens-skirmish oa-kingdoms-audio-sound)
    target_include_directories(oa-kingdoms-app-menu-sounds-data-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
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
      target_link_libraries(oa-kingdoms-app-match-mutators-data-test PRIVATE
        "$<LINK_GROUP:RESCAN,oa-app-shell-render-host,oa-app-render-pattern>")
    else()
      set_property(TARGET oa-kingdoms-app-match-mutators-data-test PROPERTY LINK_LIBRARY_OVERRIDE
        "WHOLE_ARCHIVE,oa-app-shell-render-host"
        "WHOLE_ARCHIVE,oa-app-render-pattern")
      target_link_libraries(oa-kingdoms-app-match-mutators-data-test PRIVATE
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,oa-app-shell-render-host,oa-app-render-pattern>")
    endif()
  endif()
  oa_add_module_test(kingdoms-app tests/runtime_test.cpp
    PRIVATE oa-kingdoms-app oa-ui-first-run oa-kingdoms-ui-gui oa-formats-hpi oa-test-support
      oa-ui-settings oa-platform-preferences oa-kingdoms-present-output oa-kingdoms-present-surface
      oa-platform-shims oa-platform-display-modes oa-kingdoms-ui-screens-multiplayer
      oa-kingdoms-session-recorder oa-kingdoms-session-recorder-test-relay
      oa-kingdoms-session-recording-test-capture oa-kingdoms-ui-screens-skirmish
      ${oa_kingdoms_app_test_pattern} oa-options oa-app-automation-input oa-formats-gui
      oa-test-game-data)
  target_compile_definitions(oa-kingdoms-app-test PRIVATE
    "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\"")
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
  oa_add_module_test(kingdoms-app-controls tests/controls_test.cpp
    PRIVATE oa-kingdoms-app oa-formats-hpi oa-formats-gui oa-formats-png oa-kingdoms-core-ui
      oa-kingdoms-present-surface oa-present-game-text oa-test-support ${oa_kingdoms_app_test_pattern} oa-options)
  target_include_directories(oa-kingdoms-app-controls-test PRIVATE src)
  oa_copy_text_fonts(oa-kingdoms-app-controls-test "$<TARGET_FILE_DIR:oa-kingdoms-app-controls-test>")

  oa_add_module_test(kingdoms-app-campaign tests/campaign_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-frontend oa-kingdoms-ui-screens-campaign
      oa-kingdoms-data-campaign oa-data-campaign-file oa-kingdoms-sim-scenario oa-formats-gui
      oa-formats-hpi oa-kingdoms-present-surface oa-test-support oa-test-game-data oa-options)
  target_include_directories(oa-kingdoms-app-campaign-test PRIVATE src)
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

  # runtime.hpp and runtime_calls.hpp pull the screen headers the menu-play
  # tests already link. The input test does not include those headers.
  oa_add_module_test(kingdoms-app-pad-menus tests/pad_menu_pointer_test.cpp
    PRIVATE ${oa_kingdoms_menu_play_libraries} oa-ui-pad-controls oa-ui-oa-layer)
  target_include_directories(oa-kingdoms-app-pad-menus-test PRIVATE src tests
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  oa_copy_text_fonts(oa-kingdoms-app-pad-menus-test
    "$<TARGET_FILE_DIR:oa-kingdoms-app-pad-menus-test>")
  if(OA_BUILD_PLATFORM)
    target_link_libraries(oa-kingdoms-app-pad-menus-test PRIVATE SDL3::SDL3)
    # The shell renderer and its pattern picture refer to each other. A linker
    # that walks each archive once needs the pair in a rescan group.
    if(CMAKE_CXX_LINK_GROUP_USING_RESCAN_SUPPORTED OR CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED)
      target_link_libraries(oa-kingdoms-app-pad-menus-test PRIVATE
        "$<LINK_GROUP:RESCAN,oa-app-shell-render-host,oa-app-render-pattern>")
    else()
      set_property(TARGET oa-kingdoms-app-pad-menus-test PROPERTY LINK_LIBRARY_OVERRIDE
        "WHOLE_ARCHIVE,oa-app-shell-render-host"
        "WHOLE_ARCHIVE,oa-app-render-pattern")
      target_link_libraries(oa-kingdoms-app-pad-menus-test PRIVATE
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,oa-app-shell-render-host,oa-app-render-pattern>")
    endif()
  endif()

  oa_add_module_test(kingdoms-app-input tests/menu_input_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-language oa-kingdoms-ui-gui
      oa-kingdoms-ui-screens-campaign oa-kingdoms-platform oa-kingdoms-data-campaign
      oa-kingdoms-sim-scenario oa-formats-tdf oa-formats-gui oa-platform-preferences
      oa-kingdoms-present-surface oa-ui-key-bindings oa-kingdoms-audio-music oa-formats-hpi
      oa-formats-ota oa-formats-tnt oa-kingdoms-netgame-lobby oa-kingdoms-ui-frontend
      oa-data-languages oa-kingdoms-core-game oa-kingdoms-core-net oa-kingdoms-netgame-transport
      oa-app-automation-input oa-ui-first-run oa-ui-settings oa-test-support
      ${oa_kingdoms_app_test_pattern} oa-options)
  target_include_directories(oa-kingdoms-app-input-test PRIVATE src)

  oa_add_module_test(kingdoms-app-dialogs-data tests/dialogs_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-app-multiplayer-fixture oa-kingdoms-platform
      oa-kingdoms-ui-screens-loadsave oa-platform-display-modes oa-kingdoms-ui-screens-multiplayer
      oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-ingame-menus
      oa-kingdoms-ui-screens-dialogs oa-app-automation-input oa-formats-gui oa-formats-hpi
      oa-kingdoms-ui-screens-movies oa-audio-output oa-ui-key-bindings oa-ui-first-run
      oa-ui-settings oa-kingdoms-ui-shell oa-platform-shims oa-platform-preferences oa-base-bytes
      oa-data-languages oa-test-game-data oa-test-support ${oa_kingdoms_app_test_pattern}
      oa-options)
  target_include_directories(oa-kingdoms-app-dialogs-data-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  oa_kingdoms_game_data_tests(kingdoms-app-dialogs-data)
  target_compile_definitions(oa-kingdoms-app-dialogs-data-test PRIVATE
    "OA_INTERFACE_WORDS=\"${PROJECT_SOURCE_DIR}/languages/interface.tdf\"")
  # A host's room and the lists of maps with a map pack's map that cannot be played.
  add_test(NAME kingdoms-app-map-pack-rooms-data COMMAND oa-kingdoms-app-dialogs-data-test map-packs)
  oa_kingdoms_game_data_tests(kingdoms-app-map-pack-rooms-data)
  set_tests_properties(kingdoms-app-dialogs-data PROPERTIES TIMEOUT 180)

  oa_add_module_test(kingdoms-app-finish tests/finish_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-gui oa-kingdoms-ui-screens-endgame
      oa-kingdoms-netgame-match-status oa-kingdoms-ui-screens-loadsave
      oa-kingdoms-ui-screens-loadsave-test-bank oa-platform-display-modes
      oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-screens-options
      oa-kingdoms-ui-screens-ingame-menus oa-kingdoms-ui-screens-dialogs
      oa-kingdoms-ui-screens-movies oa-kingdoms-sim-scenario oa-formats-ota oa-formats-tnt
      oa-formats-hpi oa-formats-gui oa-audio-output oa-app-automation-input oa-ui-key-bindings
      oa-ui-first-run oa-ui-settings oa-kingdoms-ui-shell oa-platform-shims oa-platform-preferences
      oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  target_include_directories(oa-kingdoms-app-finish-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-finish-test PRIVATE oa-ui-map-previews)
  add_test(NAME kingdoms-app-finish-data COMMAND oa-kingdoms-app-finish-test --data)
  oa_kingdoms_game_data_tests(kingdoms-app-finish-data)
  set_tests_properties(kingdoms-app-finish-data PROPERTIES TIMEOUT 180)
  # A battle over before its first frame is drawn, without a window and with one.
  add_test(NAME kingdoms-app-finish-undrawn-data
    COMMAND oa-kingdoms-app-finish-test --undrawn)
  oa_kingdoms_game_data_tests(kingdoms-app-finish-undrawn-data)

  # Open Annihilation's own screens over a run of Kingdoms. They need the OA
  # layer, which the platform layer brings, and the interface's typefaces.
  if(OA_BUILD_PLATFORM)
    target_compile_definitions(oa-kingdoms-app-finish-test PRIVATE OA_KINGDOMS_TEST_WINDOW=1)
    target_link_libraries(oa-kingdoms-app-finish-test PRIVATE oa-ui-oa-layer)
    add_test(NAME kingdoms-app-finish-undrawn-window-data
      COMMAND oa-kingdoms-app-finish-test --undrawn-window)
    oa_kingdoms_game_data_tests(kingdoms-app-finish-undrawn-window-data)
    set_property(TEST kingdoms-app-finish-undrawn-window-data APPEND PROPERTY ENVIRONMENT
      "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
    oa_add_module_test(kingdoms-app-oa-screens tests/oa_screens_test.cpp
      PRIVATE oa-kingdoms-app oa-ui-oa-layer oa-ui-first-run oa-app-content
        oa-app-package-install-held-files oa-formats-zip oa-netgame-http-fixture oa-ui-settings
        oa-ui-game-switch oa-ui-library oa-ui-kit oa-ui-engine-settings oa-app-automation-input
        oa-app-shell-user-folder oa-kingdoms-ui-language oa-kingdoms-platform
        oa-platform-preferences oa-data-languages oa-formats-gui oa-kingdoms-ui-screens-multiplayer
        oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-ingame-menus
        oa-kingdoms-ui-screens-loadsave oa-kingdoms-ui-screens-dialogs
        oa-kingdoms-ui-screens-movies oa-kingdoms-ui-shell oa-kingdoms-audio-sound
        oa-kingdoms-audio-music oa-audio-output oa-ui-key-bindings oa-ui-key-editor
        oa-platform-shims oa-test-support ${oa_kingdoms_app_test_pattern} oa-options)
    target_include_directories(oa-kingdoms-app-oa-screens-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    oa_copy_text_fonts(oa-kingdoms-app-oa-screens-test
      "$<TARGET_FILE_DIR:oa-kingdoms-app-oa-screens-test>")

    add_executable(oa-kingdoms-app-classic-fonts-test tests/classic_fonts_test.cpp)
    target_include_directories(oa-kingdoms-app-classic-fonts-test PRIVATE src)
    target_link_libraries(oa-kingdoms-app-classic-fonts-test PRIVATE oa-kingdoms-app
      oa-ui-oa-layer oa-ui-kit oa-formats-hpi oa-present-game-text oa-test-game-data oa-test-support oa-options)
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
  oa_add_module_test(kingdoms-app-extension tests/extension_table_test.cpp
    PRIVATE oa-kingdoms-app oa-test-support oa-platform-shims oa-options)

  # The War Room entry pressed in the running game, with an extension of the
  # test's own in the list the build generates.
  oa_add_module_test(kingdoms-app-war-room-entry-data tests/war_room_entry_test.cpp
    PRIVATE oa-kingdoms-app oa-test-support oa-test-game-data oa-platform-shims
      ${oa_kingdoms_app_test_pattern} oa-options)
  oa_kingdoms_game_data_tests(kingdoms-app-war-room-entry-data)
  set_tests_properties(kingdoms-app-war-room-entry-data PROPERTIES TIMEOUT 180)
  set_property(TEST kingdoms-app-war-room-entry-data APPEND PROPERTY ENVIRONMENT
    "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")

  # The share question after a recorded For Fun battle, through the War Room
  # extension and the pretend service the other War Room checks use. The
  # program is built with the app so it can see this module's sources.
  if(OA_BUILD_PLATFORM)
    add_executable(oa-kingdoms-warroom-share-battle-test tests/share_battle_test.cpp)
    target_include_directories(oa-kingdoms-warroom-share-battle-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_link_libraries(oa-kingdoms-warroom-share-battle-test PRIVATE
      oa-kingdoms-app oa-boneyards-kingdoms-warroom oa-boneyards-client oa-platform-shims
      oa-test-support oa-test-game-data oa-options oa-ui-oa-layer
      oa-app-shell-render-host oa-app-render-pattern)
    target_compile_definitions(oa-kingdoms-warroom-share-battle-test PRIVATE
      "OA_KINGDOMS_WARROOM_TEST_DATA=\"${CMAKE_SOURCE_DIR}/src/boneyards/kingdoms/warroom/tests/data\"")
    add_test(NAME kingdoms-warroom-share-battle COMMAND oa-kingdoms-warroom-share-battle-test)
    oa_kingdoms_game_data_tests(kingdoms-warroom-share-battle)
    set_tests_properties(kingdoms-warroom-share-battle PROPERTIES TIMEOUT 180)
    set_property(TEST kingdoms-warroom-share-battle APPEND PROPERTY ENVIRONMENT
      "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")
  endif()

  oa_add_module_test(kingdoms-app-data tests/install_test.cpp
    PRIVATE oa-kingdoms-app oa-ui-first-run oa-kingdoms-ui-gui oa-formats-hpi
      oa-kingdoms-ui-screens-skirmish oa-formats-ota oa-formats-tnt oa-kingdoms-ui-screens-options
      oa-kingdoms-ui-screens-campaign oa-kingdoms-data-campaign oa-kingdoms-sim-scenario
      oa-base-sha256 oa-kingdoms-platform oa-test-support oa-test-game-data
      ${oa_kingdoms_app_test_pattern} oa-options oa-kingdoms-ui-screens-movies
      oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-screens-ingame-menus
      oa-kingdoms-ui-screens-loadsave oa-formats-gui oa-audio-output oa-kingdoms-audio-music
      oa-app-automation-input oa-ui-key-bindings oa-ui-settings oa-kingdoms-ui-shell
      oa-kingdoms-ui-screens-dialogs oa-platform-shims oa-platform-preferences oa-base-bytes
      oa-kingdoms-data-languages)
  target_include_directories(oa-kingdoms-app-data-test PRIVATE src
    $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
  target_compile_definitions(oa-kingdoms-app-data-test PRIVATE
    "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\"")
  oa_kingdoms_game_data_tests(kingdoms-app-data)
  set_tests_properties(kingdoms-app-data PROPERTIES TIMEOUT 180)
  add_test(NAME kingdoms-app-name-box-data COMMAND oa-kingdoms-app-data-test --name-box)
  oa_kingdoms_game_data_tests(kingdoms-app-name-box-data)
  set_tests_properties(kingdoms-app-name-box-data PROPERTIES TIMEOUT 180)

  # The campaigns' films before and after their chapters, each part on its own.
  add_executable(oa-kingdoms-app-campaign-films-test tests/campaign_films_test.cpp)
  target_include_directories(oa-kingdoms-app-campaign-films-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-campaign-films-test PRIVATE oa-ui-map-previews)
  target_link_libraries(oa-kingdoms-app-campaign-films-test PRIVATE oa-kingdoms-app
    oa-kingdoms-data-campaign oa-kingdoms-data-languages oa-kingdoms-netgame-match-status
    oa-kingdoms-sim-scenario oa-kingdoms-ui-screens-endgame
    oa-formats-bink oa-formats-gui oa-formats-hpi oa-formats-tdf
    oa-ui-first-run oa-ui-settings oa-ui-key-bindings oa-app-automation-input oa-audio-output
    oa-kingdoms-audio-music oa-kingdoms-platform oa-kingdoms-ui-gui oa-kingdoms-ui-shell
    oa-kingdoms-ui-screens-campaign oa-kingdoms-ui-screens-dialogs
    oa-kingdoms-ui-screens-ingame-menus oa-kingdoms-ui-screens-loadsave
    oa-kingdoms-ui-screens-movies oa-kingdoms-ui-screens-multiplayer
    oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-skirmish oa-platform-preferences
    oa-platform-shims oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  foreach(part victory skipped missing book saved ending alternate)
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
  oa_add_module_test(kingdoms-app-campaign-flow tests/campaign_flow_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-data-campaign oa-kingdoms-data-defs-sides oa-formats-hpi
      oa-formats-tdf oa-kingdoms-platform oa-platform-preferences oa-platform-shims oa-test-support
      oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  oa_kingdoms_game_data_tests(kingdoms-app-campaign-flow)
  # Each chapter loads its mission, so both books take longer than a menu pass.
  set_tests_properties(kingdoms-app-campaign-flow PROPERTIES TIMEOUT 900)
  set_property(TEST kingdoms-app-campaign-flow APPEND PROPERTY ENVIRONMENT
    "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")
  if(OA_BUILD_PLATFORM)
    oa_add_module_test(kingdoms-app-sound-data tests/game_sound_test.cpp
      PRIVATE SDL3::SDL3 oa-kingdoms-data-languages oa-kingdoms-app oa-kingdoms-ui-gui oa-audio-sdl
        ${oa_kingdoms_app_test_pattern} oa-ui-oa-layer oa-ui-kit oa-kingdoms-ui-screens-skirmish
        oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-multiplayer
        oa-kingdoms-ui-screens-options oa-platform-display-modes oa-kingdoms-audio-sound
        oa-kingdoms-audio-music oa-kingdoms-platform oa-platform-preferences
        oa-kingdoms-ui-screens-ingame-menus oa-kingdoms-ui-screens-loadsave
        oa-kingdoms-ui-screens-movies oa-formats-gui oa-app-automation-input oa-ui-key-bindings
        oa-ui-first-run oa-ui-settings oa-ui-engine-settings oa-kingdoms-ui-shell oa-platform-shims
        oa-test-support oa-test-game-data oa-options)
    target_include_directories(oa-kingdoms-app-sound-data-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    # Use the game's typefaces for the settings dialog and its slider hit areas.
    oa_copy_text_fonts(oa-kingdoms-app-finish-test "$<TARGET_FILE_DIR:oa-kingdoms-app-finish-test>")
    oa_copy_text_fonts(oa-kingdoms-app-sound-data-test "$<TARGET_FILE_DIR:oa-kingdoms-app-sound-data-test>")
    oa_kingdoms_game_data_tests(kingdoms-app-sound-data)
    set_property(TEST kingdoms-app-sound-data APPEND PROPERTY ENVIRONMENT
      "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")
    target_link_libraries(oa-kingdoms-app-data-test PRIVATE SDL3::SDL3)
    target_compile_definitions(oa-kingdoms-app-data-test PRIVATE OA_KINGDOMS_TEST_WINDOW=1)
    set_property(TEST kingdoms-app-data APPEND PROPERTY ENVIRONMENT
      "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")
  endif()

  oa_add_module_test(kingdoms-app-loadsave tests/loadsave_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-screens-loadsave
      oa-kingdoms-ui-screens-loadsave-test-bank oa-kingdoms-present-surface oa-app-automation-input
      ${oa_kingdoms_app_test_pattern} oa-test-support oa-test-game-data oa-options oa-ui-first-run
      oa-ui-settings)
  target_include_directories(oa-kingdoms-app-loadsave-test PRIVATE src)
  if(OA_BUILD_PLATFORM)
    target_compile_definitions(oa-kingdoms-app-loadsave-test PRIVATE OA_KINGDOMS_TEST_WINDOW=1)
    target_link_libraries(oa-kingdoms-app-loadsave-test PRIVATE SDL3::SDL3 oa-platform-display-modes
      oa-ui-key-bindings)
    set_tests_properties(kingdoms-app-loadsave PROPERTIES
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
  endif()
  oa_kingdoms_game_data_tests(kingdoms-app-loadsave)

  # Either the installed bundle itself or the unpacked demo distribution.
  set(oa_kingdoms_demo "$ENV{OA_KINGDOMS_DEMO_DIR}")
  if(EXISTS "${oa_kingdoms_demo}/files/TA_Kingdoms_Demo/demo.hpi")
    string(APPEND oa_kingdoms_demo "/files/TA_Kingdoms_Demo")
  endif()
  oa_add_module_test(kingdoms-app-demo tests/demo_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-gui oa-formats-hpi oa-formats-gui
      oa-platform-preferences oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern}
      oa-options)
  target_include_directories(oa-kingdoms-app-demo-test PRIVATE src)

  oa_add_module_test(kingdoms-app-language-data tests/language_menu_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-language oa-kingdoms-ui-hud
      oa-kingdoms-ui-screens-movies oa-kingdoms-data-languages oa-formats-gui oa-formats-hpi
      oa-formats-tdf oa-formats-fnt oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-campaign
      oa-kingdoms-platform oa-kingdoms-ui-screens-endgame oa-kingdoms-ui-screens-loadsave
      oa-kingdoms-ui-screens-multiplayer oa-kingdoms-netgame-lobby oa-kingdoms-netgame-match-status
      oa-kingdoms-sim-core oa-kingdoms-sim-scenario oa-app-automation-input oa-platform-preferences
      oa-data-languages oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern}
      oa-options)
  target_include_directories(oa-kingdoms-app-language-data-test PRIVATE src)
  oa_kingdoms_game_data_tests(kingdoms-app-language-data)

  # A Kingdoms pack replaces one string and the speech line. A Total
  # Annihilation pack gives its interface texts alone, or is not offered.
  oa_add_module_test(kingdoms-app-language-packs tests/language_packs_test.cpp
    PRIVATE oa-kingdoms-app oa-kingdoms-ui-language oa-kingdoms-ui-hud
      oa-kingdoms-ui-screens-movies oa-kingdoms-data-languages oa-formats-gui oa-formats-hpi
      oa-formats-tdf oa-formats-fnt oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-campaign
      oa-kingdoms-platform oa-kingdoms-data-campaign oa-data-campaign-file oa-kingdoms-sim-scenario
      oa-kingdoms-present-surface oa-platform-preferences oa-data-languages oa-app-automation-input
      oa-audio-output oa-ui-key-bindings oa-ui-first-run oa-ui-settings oa-ui-kit
      oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-screens-loadsave
      oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-ingame-menus oa-kingdoms-ui-shell
      oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  target_include_directories(oa-kingdoms-app-language-packs-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-language-packs-test PRIVATE oa-ui-map-previews)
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
    oa_add_module_test(kingdoms-app-language-change tests/language_change_test.cpp
      PRIVATE oa-kingdoms-app oa-ui-first-run oa-app-shell-settings-sink oa-kingdoms-ui-language
        oa-kingdoms-platform oa-platform-preferences oa-ui-engine-settings oa-ui-game-switch
        oa-ui-settings ${oa_kingdoms_app_test_pattern} oa-test-support oa-options)
    target_include_directories(oa-kingdoms-app-language-change-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)

    # The OA layer's mutator and brain pickers over the installed room of Play
    # the Machine: where each room's buttons stand, and what a choice made
    # with pointer input leaves for the next match.
    oa_add_module_test(kingdoms-app-setup-pickers-data tests/setup_pickers_test.cpp
      PRIVATE oa-kingdoms-app oa-ui-first-run oa-kingdoms-data-mods oa-ui-oa-layer
        oa-ui-map-browser oa-ui-brain-picker oa-ui-mutator-picker oa-ui-pad-controls
        SDL3::SDL3
        ${oa_kingdoms_app_test_pattern} oa-test-support oa-test-game-data oa-options)
    target_include_directories(oa-kingdoms-app-setup-pickers-data-test PRIVATE src
      $<TARGET_PROPERTY:oa-kingdoms-app,INCLUDE_DIRECTORIES>)
    target_compile_definitions(oa-kingdoms-app-setup-pickers-data-test PRIVATE
      "OA_INTERFACE_WORDS=\"${PROJECT_SOURCE_DIR}/languages/interface.tdf\""
      "OA_BRAINS_FOLDER=\"${PROJECT_SOURCE_DIR}/brains\"")
    oa_copy_text_fonts(oa-kingdoms-app-setup-pickers-data-test
      "$<TARGET_FILE_DIR:oa-kingdoms-app-setup-pickers-data-test>")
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
      add_test(NAME native-kingdoms-demo-play COMMAND ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_demo_play.py"
        --native $<TARGET_FILE:oa-game> --demo "${oa_kingdoms_demo}")
      set_tests_properties(native-kingdoms-demo-play PROPERTIES TIMEOUT 300
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        ENVIRONMENT_MODIFICATION "PYTHONUTF8=set:1")
    endif()
    # The game as these checks start it, and without a window.
    set(oa_kingdoms_game $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    set(oa_headless_game $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
    set(oa_kingdoms_window --set SDL_VIDEO_DRIVER=dummy --set SDL_AUDIO_DRIVER=dummy
      --set SDL_RENDER_DRIVER=software)

    # Registers a check whose command is a script of tests/ and its arguments,
    # with the options of oa_add_kingdoms_native_check().
    function(oa_kingdoms_script_check name script)
      cmake_parse_arguments(PARSE_ARGV 2 check "" "" "")
      get_filename_component(script "${script}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/tests")
      oa_add_kingdoms_native_check(${name} ${Python3_EXECUTABLE} "${script}" ${check_UNPARSED_ARGUMENTS})
    endfunction()

    # Registers a check whose script plays both games, where both are installed.
    function(oa_both_games_script_check name script)
      if(NOT IS_DIRECTORY "${OA_GAME_DIR}" OR NOT IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}")
        return()
      endif()
      cmake_parse_arguments(PARSE_ARGV 2 check "" "" "PROPERTIES")
      get_filename_component(script "${script}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/tests")
      add_test(NAME ${name} COMMAND ${Python3_EXECUTABLE} "${script}" ${check_UNPARSED_ARGUMENTS})
      set_tests_properties(${name} PROPERTIES ${check_PROPERTIES})
      set_property(TEST ${name} APPEND PROPERTY ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR}"
        "OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
    endfunction()

    # Writes <output>, the whole of what a run must print, from
    # tests/expected/<name>.txt. A line that holds only @part@ stands for the
    # lines the caller has in a variable of that name, or else for those of
    # tests/expected/parts/<part>.txt, which several reports begin with. Any
    # other @value@ is the caller's variable, which must be set, if only to "".
    function(oa_kingdoms_expected name output)
      set(folder "${CMAKE_CURRENT_SOURCE_DIR}/tests/expected")
      set(files "${folder}/${name}.txt")
      file(READ "${files}" text)
      while("\n${text}" MATCHES "\n@([a-z-]+)@\n")
        set(part "${CMAKE_MATCH_1}")
        if(DEFINED ${part})
          set(lines "${${part}}")
        else()
          list(APPEND files "${folder}/parts/${part}.txt")
          file(READ "${folder}/parts/${part}.txt" lines)
        endif()
        string(REPLACE "@${part}@\n" "${lines}" text "${text}")
      endwhile()
      string(REGEX MATCHALL "@[A-Za-z0-9_]+@" values "${text}")
      foreach(value IN LISTS values)
        string(REPLACE "@" "" value "${value}")
        if(NOT DEFINED ${value})
          message(FATAL_ERROR "tests/expected/${name}.txt: the caller sets no \"${value}\"")
        endif()
      endforeach()
      string(CONFIGURE "${text}" text @ONLY)
      file(WRITE "${output}" "${text}")
      set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${files})
    endfunction()

    # Registers a check that runs the game once without a window and holds it
    # to status 0 and its whole report:
    #   oa_kingdoms_headless_check(<name> <path> [EXPECTED <file>...] [CHECK <option>...]
    #     [GAME <argument>...] [PROPERTIES <property> <value>...])
    # The files of the run begin with <path>, the expected report <path>.txt
    # among them; EXPECTED names another, or several the run may equal one of.
    # CHECK holds further options of check_native_start.py.
    function(oa_kingdoms_headless_check name path)
      cmake_parse_arguments(PARSE_ARGV 2 run "" "" "EXPECTED;CHECK;GAME;PROPERTIES")
      if(NOT run_EXPECTED)
        set(run_EXPECTED "${path}.txt")
      endif()
      list(TRANSFORM run_EXPECTED PREPEND "--stdout;")
      oa_kingdoms_script_check(${name} check_native_start.py --status 0 ${run_EXPECTED}
        --home "${path}-home" ${oa_kingdoms_window} ${run_CHECK}
        -- ${oa_kingdoms_game} --headless-check ${run_GAME} PROPERTIES ${run_PROPERTIES})
    endfunction()

    set(events "")
    set(presented "presented in the window")
    oa_kingdoms_expected(main-menu "${oa_kingdoms_checks}/main-menu.txt")
    set(presented "not presented: this run has no window")
    oa_kingdoms_expected(main-menu "${oa_kingdoms_checks}/main-menu-headless.txt")
    set(oa_match_usage
      "--match-ticks needs --headless-check with either --terrain and one frame or menu --input-events.")
    file(WRITE "${oa_kingdoms_checks}/refused-match.txt" "${oa_match_usage}\n")
    # The main menu as the window shows it: the installation's background
    # picture, Options, Exit, Library, Settings, the version text and the
    # cursor with the pointer at 0,0, where it rests until it moves, in the
    # frame's colours, 640x480, written as a binary PPM.
    # The Version control's caption names this build, so the digest leaves that
    # band out: the check paints it one colour first. The control is at
    # 174,408, 295x14, and its caption draws two rows below that.
    set(oa_kingdoms_version_band --cover 174 408 295 16)
    set(oa_kingdoms_menu_picture
      --size 640x480 ${oa_kingdoms_version_band}
      --sha256 283612f9c8299228e072e4763f38ca79be1976e3c05236769800a859e93b00cb)
    oa_kingdoms_script_check(native-kingdoms-bench "${PROJECT_SOURCE_DIR}/tools/check_native_bench.py"
      --kingdoms check --native $<TARGET_FILE:oa-game> --game-dir "${OA_KINGDOMS_GAME_DIR}"
      PROPERTIES TIMEOUT 300)
    # --benchmark-suite battle: four short battles, each by its own renderer.
    oa_kingdoms_script_check(native-kingdoms-benchmark-suite
      "${PROJECT_SOURCE_DIR}/tools/check_native_benchmark_suite.py"
      --kingdoms --native $<TARGET_FILE:oa-game> --game-dir "${OA_KINGDOMS_GAME_DIR}"
      PROPERTIES TIMEOUT 600)
    # The version line at 640x480 and 1920x1080, in each language the menus ship.
    oa_kingdoms_script_check(native-kingdoms-menu-version check_native_menu_version.py
      "${oa_kingdoms_checks}/menu-version" -- ${oa_kingdoms_game}
      PROPERTIES TIMEOUT 180)
    oa_kingdoms_script_check(native-kingdoms-main-menu check_native_start.py --status 0
      --stdout "${oa_kingdoms_checks}/main-menu.txt" --home "${oa_kingdoms_checks}/main-menu-home"
      ${oa_kingdoms_window}
      --picture "${oa_kingdoms_checks}/main-menu.ppm" ${oa_kingdoms_menu_picture}
      -- ${oa_kingdoms_game} --frames 3 --snapshot "${oa_kingdoms_checks}/main-menu.ppm"
      PROPERTIES TIMEOUT 120)
    oa_kingdoms_script_check(native-kingdoms-main-menu-folder check_native_start.py --status 0
      --stdout "${oa_kingdoms_checks}/main-menu-headless.txt"
      --home "${oa_kingdoms_checks}/main-menu-folder-home" --unset OA_KINGDOMS_GAME_DIR
      --picture "${oa_kingdoms_checks}/main-menu-headless.ppm" ${oa_kingdoms_menu_picture}
      -- $<TARGET_FILE:oa-game> --game kingdoms --game-dir "${OA_KINGDOMS_GAME_DIR}" --skip-intro
      --mute --headless-check --snapshot "${oa_kingdoms_checks}/main-menu-headless.ppm"
      PROPERTIES TIMEOUT 120)
    oa_kingdoms_script_check(native-kingdoms-refuses-match check_native_start.py --status 2
      --stderr "${oa_kingdoms_checks}/refused-match.txt"
      --absent "${oa_kingdoms_checks}/refused-match.trace"
      --home "${oa_kingdoms_checks}/refused-match-home" ${oa_kingdoms_window}
      -- ${oa_kingdoms_game} --headless-check --match-ticks 300 --seed 7
      --trace-digest "${oa_kingdoms_checks}/refused-match.trace"
      PROPERTIES TIMEOUT 120)
    oa_kingdoms_script_check(native-kingdoms-library check_native_library.py
      --home "${oa_kingdoms_checks}/library-home" ${oa_kingdoms_window} -- ${oa_kingdoms_game}
      --frames 8 PROPERTIES TIMEOUT 180)
    # The Active tab's expansions, with The Iron Plague and without its archives.
    oa_kingdoms_script_check(native-kingdoms-library-expansions check_native_library_expansions.py
      -- ${oa_kingdoms_game} PROPERTIES TIMEOUT 300)
    # The same Library while its mod is played: what is made for that mod fits.
    oa_kingdoms_script_check(native-kingdoms-library-played check_native_library.py --played
      --home "${oa_kingdoms_checks}/library-played-home" ${oa_kingdoms_window}
      -- ${oa_kingdoms_game} --frames 8 PROPERTIES TIMEOUT 180)
    # Settings and the Library over the main menu and a battle, in three
    # windows, at the windows' own pixels and the player's interface size.
    oa_kingdoms_script_check(native-kingdoms-overlay check_native_overlay.py -- ${oa_kingdoms_game}
      PROPERTIES TIMEOUT 300 PROCESSORS 3)
    # The menus, their boxes, OA's dialogs and a battle in windows smaller than
    # the menus' own canvas: drawn whole, and pressed where they are drawn.
    oa_kingdoms_script_check(native-kingdoms-small-window check_native_small_window.py
      -- ${oa_kingdoms_game} PROPERTIES TIMEOUT 300 PROCESSORS 4)
    # The welcome over the main menu, in four windows: its three steps, the
    # OA buttons in their spotlight, the menu after it and the next start, and
    # a language pack a registry on this machine serves.
    set(oa_kingdoms_tour_tool)
    if(TARGET oa-tool)
      set(oa_kingdoms_tour_tool --tool $<TARGET_FILE:oa-tool>)
    endif()
    oa_kingdoms_script_check(native-kingdoms-tour check_native_tour.py ${oa_kingdoms_tour_tool}
      -- ${oa_kingdoms_game} PROPERTIES TIMEOUT 300 PROCESSORS 4)
    # The screen size and the renderer a player chooses, in the battle they
    # give, and with both games installed the window's size and place from
    # one game to the other and back.
    set(oa_kingdoms_both)
    if(IS_DIRECTORY "${OA_GAME_DIR}")
      set(oa_kingdoms_both --game-dir "${OA_GAME_DIR}")
    endif()
    oa_kingdoms_script_check(native-kingdoms-display check_native_display.py ${oa_kingdoms_both}
      $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 300 PROCESSORS 3)
    # The setup's copy from a changed place, cancelled and killed, and a start
    # on a damaged copy, at two window sizes.
    oa_kingdoms_script_check(native-kingdoms-changed-files check_native_changed_files.py
      $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 300 PROCESSORS 4)
    # A switch for each installed graphics pack, worked in Settings over a
    # battle in each renderer: no heading without a pack for Kingdoms, 0
    # stored for a pack turned off, kept by the next start. The battle has a
    # lodestone the pack gives a model of, which goes and comes as OK closes
    # Settings.
    oa_kingdoms_script_check(native-kingdoms-graphics-packs check_native_settings.py
      $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 300 PROCESSORS 3)
    # Choices after a failed start and an interruption, including loading a saved battle.
    if(TARGET oa-tool)
      foreach(size IN ITEMS 640x480 1920x1080)
        oa_kingdoms_script_check(native-kingdoms-start-questions-${size}
          check_native_start_questions.py $<TARGET_FILE:oa-game> $<TARGET_FILE:oa-tool> ${size}
          PROPERTIES TIMEOUT 600)
      endforeach()
    endif()
    # A pack of made-up words for every text id and file, and every screen played with it:
    # each text that is not the pack's needs a reason in the check. The first configure of a
    # build comes here before OA_BONEYARDS has its value, which is on by default. Its three
    # scenes of network battles go on to their last frame, on a Mac one after another.
    if(TARGET oa-tool AND (NOT DEFINED OA_BONEYARDS OR OA_BONEYARDS))
      oa_kingdoms_script_check(native-kingdoms-pack-texts check_native_pack_texts.py
        $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game> HOSTS PROPERTIES TIMEOUT 1800 PROCESSORS 16)
      # One for each of its three network battles, beside the menus' rooms.
      oa_kingdoms_more_addresses(native-kingdoms-pack-texts 3)
    endif()
    # A graphics pack from a registry on this machine: found, installed by GET,
    # turned off, updated and still off, and removed, by input events. Then a
    # mutator and a brain from it are chosen in a battle room and played.
    if(TARGET oa-tool)
      oa_kingdoms_script_check(native-kingdoms-map-packs check_native_map_packs.py
        $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game> HOSTS PROPERTIES TIMEOUT 600 PROCESSORS 2)
      oa_kingdoms_script_check(native-kingdoms-room-missing check_native_room_missing.py
        $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game> HOSTS PROPERTIES TIMEOUT 360 PROCESSORS 2)
      oa_kingdoms_script_check(native-kingdoms-library-registry check_native_library_registry.py
        --tool $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>
        HOSTS PROPERTIES TIMEOUT 600 PROCESSORS 4)
    endif()
    # One player shares a recording, the other downloads it and watches the battle.
    oa_kingdoms_script_check(native-kingdoms-replays-core-prime check_native_shared_recordings.py
      $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 300)
    # A battle's recording shared as unlisted by one account and fetched by another,
    # with a stand-in for Core Prime. The same steps run on the live service when
    # OA_REPLAY_LIVE asks for them, and skip otherwise.
    set(live_recording live/check_native_recording_round_trip.py)
    oa_kingdoms_script_check(native-kingdoms-replays-round-trip ${live_recording} --rehearse
      --game $<TARGET_FILE:oa-game> --work "${oa_kingdoms_checks}/replays-round-trip"
      HOSTS PROPERTIES TIMEOUT 300)
    oa_kingdoms_script_check(native-kingdoms-replays-live ${live_recording}
      --game $<TARGET_FILE:oa-game> --work "${oa_kingdoms_checks}/replays-live"
      HOSTS PROPERTIES TIMEOUT 4500 SKIP_RETURN_CODE 77 RESOURCE_LOCK kingdoms-live-accounts)
    # Updates in Settings, with a signed feed served on this machine: the
    # release found by itself, and Never, which says so and asks for nothing.
    oa_kingdoms_script_check(native-kingdoms-updates check_native_updates.py
      --self-update $<BOOL:${OA_SELF_UPDATE}> $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 240)
    # The report of a check, to a server on this machine: Kingdoms' own, one
    # the server refuses, none at Never, and with both games installed the
    # game each report names after a switch without leaving the program.
    if(TARGET oa-tool)
      oa_kingdoms_script_check(native-kingdoms-update-report check_native_update_report.py
        --tool $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 240
        SKIP_RETURN_CODE 77)
      oa_both_games_script_check(native-games-update-report check_native_update_report.py
        --tool $<TARGET_FILE:oa-tool> --totala-dir "${OA_GAME_DIR}" $<TARGET_FILE:oa-game>
        PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
    endif()
    # A release downloaded with a pause, installed by oa-update into a plain
    # folder, Kingdoms started again, and the kept version put back.
    if(TARGET oa-tool AND TARGET oa-update AND OA_SELF_UPDATE AND CMAKE_SYSTEM_NAME STREQUAL "Linux"
        AND IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}")
      # A game built for the native update checks launches the helper beside it.
      add_dependencies(oa-game oa-update)
      oa_kingdoms_script_check(native-kingdoms-update-install check_native_update_install.py
        --tool $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 300)
      oa_kingdoms_script_check(native-kingdoms-rollback-no-profile check_native_rollback.py
        $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 180)
      set(window_check "${PROJECT_SOURCE_DIR}/src/ui/oa-layer/tests/check_native_windows.py")
      foreach(part library updates dialogs welcome)
        oa_kingdoms_script_check(native-kingdoms-windows-${part} "${window_check}"
          $<TARGET_FILE:oa-game> $<TARGET_FILE:oa-tool> kingdoms ${part} PROPERTIES TIMEOUT 120)
        if(IS_DIRECTORY "${OA_GAME_DIR}")
          add_test(NAME native-totala-windows-${part} COMMAND ${Python3_EXECUTABLE}
            "${window_check}" $<TARGET_FILE:oa-game> $<TARGET_FILE:oa-tool> totala ${part})
          set_tests_properties(native-totala-windows-${part} PROPERTIES TIMEOUT 120
            ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR}")
        endif()
      endforeach()
      if(EXISTS "${oa_kingdoms_demo}/demo.hpi")
        oa_both_games_script_check(native-games-windows-demo "${window_check}"
          $<TARGET_FILE:oa-game> $<TARGET_FILE:oa-tool> totala demo PROPERTIES TIMEOUT 120
          ENVIRONMENT "OA_KINGDOMS_DEMO_DIR=${oa_kingdoms_demo}")
      endif()
      oa_both_games_script_check(native-games-rollback-library check_native_rollback.py
        $<TARGET_FILE:oa-game> --totala-dir "${OA_GAME_DIR}" PROPERTIES TIMEOUT 240)
    endif()
    # Settings over the main menu, a battle's menu and exit panel and the menu
    # looked at before a game, in three windows: Cancel, OK, the key editor,
    # and the scale Interface size gives the dialog, which HUD scaling leaves.
    oa_kingdoms_script_check(native-kingdoms-game-surface check_native_settings.py --surface
      $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 300 PROCESSORS 6)
    # What Settings' rows say and do: the renderer's line, the game's files
    # over Game Content's buttons, the Classic look, a language as it is
    # chosen, and no row that does nothing in Kingdoms.
    oa_kingdoms_script_check(native-kingdoms-settings-rows check_native_settings.py --rows
      $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 240 PROCESSORS 3)
    # A video of a run (--capture-video), made by the installed ffmpeg and
    # played back: the menu, the way into a battle, the battle and its sound;
    # an encoder that stops, and with both games installed a switch, which
    # ends the video. Without ffmpeg it is skipped.
    oa_kingdoms_script_check(native-kingdoms-capture check_native_capture.py ${oa_kingdoms_both}
      $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 300 PROCESSORS 4 SKIP_RETURN_CODE 77)
    # On Windows a part of it uses the account's own folders, which other checks' games would find.
    set(oa_card_battle_alone)
    if(WIN32)
      set(oa_card_battle_alone RUN_SERIAL TRUE)
    endif()
    oa_kingdoms_script_check(native-kingdoms-card-battle check_native_display.py --card
      $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 300 PROCESSORS 3 ${oa_card_battle_alone})
    # A search for localhost reaches a listening battle. A relay-only battle
    # counts that search as a direct packet.
    oa_kingdoms_script_check(native-kingdoms-join check_native_join.py
      --home "${oa_kingdoms_checks}/join-home" ${oa_kingdoms_window} -- ${oa_kingdoms_game}
      HOSTS PROPERTIES TIMEOUT 180)
    # A build without HarfBuzz does not shape text, and offers no pack that needs it.
    set(oa_kingdoms_shaping)
    if(TARGET harfbuzz::harfbuzz)
      set(oa_kingdoms_shaping --shaping)
    endif()
    oa_kingdoms_script_check(native-kingdoms-language-pack check_native_language_pack.py
      --home "${oa_kingdoms_checks}/language-pack-home"
      --packs "${CMAKE_CURRENT_SOURCE_DIR}/../ui/language/tests/packs" ${oa_kingdoms_shaping}
      ${oa_kingdoms_window} -- ${oa_kingdoms_game} --headless-check PROPERTIES TIMEOUT 180)
    # Each host and the guest need a separate loopback address.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      oa_kingdoms_script_check(native-kingdoms-game-search check_native_game_search.py
        $<TARGET_FILE:oa-game> CORPUS PROPERTIES TIMEOUT 300)
    endif()
    # A host and a guest, each a program of its own, enter one battle room
    # through the menus and play 2400 ticks with --give-orders: both place
    # every player at the start the host drew, each sends its monarch
    # against the other's, and the two monarchs meet and hurt each other.
    # Both record the match, and both recordings play to the same end.
    oa_kingdoms_script_check(native-kingdoms-recording-keyframes check_native_recording_keyframes.py
      --scratch "${oa_kingdoms_checks}/recording-keyframes" -- ${oa_kingdoms_game}
      --headless-check HOSTS PROPERTIES TIMEOUT 900 PROCESSORS 3)
    oa_kingdoms_script_check(native-kingdoms-lan-match check_native_lan_match.py
      --scratch "${oa_kingdoms_checks}/lan-match" --ticks 2400 --fight --record
      -- ${oa_kingdoms_game} --headless-check HOSTS PROPERTIES TIMEOUT 600)
    # Each of the two games seats a computer player by a click on an empty row's
    # name and runs it, so four players start the match. Both computers build,
    # and each game ends with the same units of every player.
    oa_kingdoms_script_check(native-kingdoms-lan-computers check_native_lan_computers.py
      --scratch "${oa_kingdoms_checks}/lan-computers" --ticks 2400 -- ${oa_kingdoms_game}
      --headless-check HOSTS PROPERTIES TIMEOUT 600)
    # The same match with every standard hack that changes the rules on.
    oa_kingdoms_script_check(native-kingdoms-rule-hacks-network check_native_rule_hacks.py network
      ${oa_kingdoms_game} --headless-check HOSTS PROPERTIES TIMEOUT 600)
    # Both players have the base built that the host offers.
    oa_kingdoms_script_check(native-kingdoms-rule-hacks-base check_native_rule_hacks.py base
      ${oa_kingdoms_game} HOSTS PROPERTIES TIMEOUT 600)
    # Both players' keeps and builders follow the hacks that change orders.
    oa_kingdoms_script_check(native-kingdoms-rule-hacks-orders check_native_rule_hacks.py orders
      ${oa_kingdoms_game} HOSTS PROPERTIES TIMEOUT 600)
    # The host turns every setting of the room, in one match with the left mouse button, in
    # one with the right and in one with the keys, while the guest tries to. Both games start
    # with the host's settings.
    oa_kingdoms_script_check(native-kingdoms-room-rules check_native_room_rules.py
      --scratch "${oa_kingdoms_checks}/room-rules" -- ${oa_kingdoms_game} --headless-check
      HOSTS PROPERTIES TIMEOUT 300)
    # Three games play a map whose script gives each player an army and more men as time goes
    # by, and end with the same units. On a map whose text gives the two players different armies
    # the host has the first player's, whatever the seed. The box that turns the script off works,
    # and it stays clear on a map without one.
    oa_kingdoms_script_check(native-kingdoms-map-scripts check_native_map_scripts.py
      --scratch "${oa_kingdoms_checks}/map-scripts" -- ${oa_kingdoms_game} --headless-check
      HOSTS PROPERTIES TIMEOUT 300)
    # The host of a room of three puts one guest out and plays the other. The guest who was
    # put out is told so and comes back to the list of games.
    oa_kingdoms_script_check(native-kingdoms-room-reject check_native_room_reject.py
      --scratch "${oa_kingdoms_checks}/room-reject" -- ${oa_kingdoms_game}
      HOSTS PROPERTIES TIMEOUT 300)
    # The host leaves two matches before they are over and the guest two others, beaten
    # or with every unit standing. The other player wins all four.
    oa_kingdoms_script_check(native-kingdoms-lan-beaten check_native_lan_beaten.py
      --scratch "${oa_kingdoms_checks}/lan-beaten" -- ${oa_kingdoms_game} --headless-check
      HOSTS PROPERTIES TIMEOUT 600)
    # The host queues three buildings with Shift held. Both games play on and record the same units.
    oa_kingdoms_script_check(native-kingdoms-lan-queued-buildings
      check_native_lan_queued_buildings.py --scratch "${oa_kingdoms_checks}/lan-queued-buildings"
      -- ${oa_kingdoms_game} HOSTS PROPERTIES TIMEOUT 600)
    # The host draws lots for a god. With a definition that brings one to every game, it joins
    # each player at the same second in both games and in both recordings.
    oa_kingdoms_script_check(native-kingdoms-lan-gods check_native_lan_gods.py
      --scratch "${oa_kingdoms_checks}/lan-gods" --tool $<TARGET_FILE:oa-tool>
      -- ${oa_kingdoms_game} --headless-check HOSTS PROPERTIES TIMEOUT 300)
    # The guest's recording of a game the original Kingdoms hosted, both monarchs moved and
    # hurt. The digest is the one the guest printed when the live game ended.
    oa_kingdoms_script_check(native-kingdoms-playback-original-hosts check_native_playback.py
      --home "${oa_kingdoms_checks}/playback-original-hosts"
      --recording "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/original-hosts-game.tkd" 5000
      1b963c553aca5f76 -- ${oa_kingdoms_game} PROPERTIES TIMEOUT 120)
    if(UNIX)
      # Three live matches whose guests go away: one guest falls silent and is
      # counted down and dropped, one's connection closes, and one falls silent
      # and is voted out. The first takes the 50 seconds the rule gives it. It stops a process by signal.
      oa_kingdoms_script_check(native-kingdoms-lan-failure check_native_lan_failure.py
        --scratch "${oa_kingdoms_checks}/lan-failure" -- ${oa_kingdoms_game}
        HOSTS PROPERTIES TIMEOUT 420)
      # Live matches of three and of four players entered from the menus; the
      # host's window closes and the others agree on the new host and play on.
      oa_kingdoms_script_check(native-kingdoms-lan-players check_native_lan_players.py
        --scratch "${oa_kingdoms_checks}/lan-players" -- ${oa_kingdoms_game}
        HOSTS PROPERTIES TIMEOUT 300)
      # Live matches whose pause, speed, defeat and map transfer records must be
      # the ones two copies of the original game send.
      oa_kingdoms_script_check(native-kingdoms-lan-captures check_native_lan_captures.py
        --scratch "${oa_kingdoms_checks}/lan-captures" -- ${oa_kingdoms_game}
        HOSTS PROPERTIES TIMEOUT 450)
      # A guest downloads the room's map while a mod and a mutator made for it are played.
      oa_kingdoms_script_check(native-kingdoms-room-map check_native_room_map.py
        --scratch "${oa_kingdoms_checks}/room-map" -- ${oa_kingdoms_game}
        HOSTS PROPERTIES TIMEOUT 450)
      # With one loopback address, give each battle its own clock and report.
      # Linux can host all the scenes together and replay their recordings in parallel.
      function(oa_kingdoms_network_scenes group script)
        set(scenes ${ARGN})
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
          set(scenes all)
        endif()
        foreach(scene IN LISTS scenes)
          set(check native-kingdoms-${group})
          set(selection)
          if(NOT scene STREQUAL "all")
            string(APPEND check "-${scene}")
            set(selection --scene ${scene})
          endif()
          oa_add_kingdoms_native_check(${check} ${Python3_EXECUTABLE} -u
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/${script}" ${selection}
            --scratch "${oa_kingdoms_checks}/${group}"
            -- ${oa_kingdoms_game} HOSTS PROPERTIES TIMEOUT 450)
        endforeach()
      endfunction()
      oa_kingdoms_network_scenes(network-menu check_native_network_menu.py
        menu control leave back lost three gone room watching host host-computer host-eight)
      oa_kingdoms_network_scenes(watch-question check_native_watch_question.py yes no stay host)
    endif()
    # The same two games, each clicking its monarch and ordering it to open
    # ground, first headless and then in a window on the dummy driver: the
    # click selects and orders in both, and each order moves the monarch's
    # copy on the other game.
    oa_kingdoms_script_check(native-kingdoms-headless-click check_native_headless_click.py
      --scratch "${oa_kingdoms_checks}/headless-click" -- ${oa_kingdoms_game}
      HOSTS PROPERTIES TIMEOUT 600)

    # Some forty games one after another: three minutes on a quiet machine.
    oa_kingdoms_script_check(native-kingdoms-campaign check_native_campaign.py ${oa_headless_game}
      PROPERTIES TIMEOUT 900)
    # The players of the installed game and the player's own, and Delete's box.
    foreach(part IN ITEMS installed won delete campaigns chapters skirmishes)
      oa_kingdoms_script_check(native-kingdoms-players-${part} check_native_players.py ${part}
        ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 300)
    endforeach()
    # The first Darien chapter and a skirmish, each opened from the main menu,
    # under the private memory measured for them on a 64-bit Linux build plus
    # 4 MiB (KiB). Other builds lay memory out differently.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT OA_SANITIZERS)
      oa_kingdoms_script_check(native-kingdoms-campaign-memory check_native_campaign_memory.py
        108764 103800 ${oa_headless_game})
      # A battle in Software with a graphics pack installed and turned off,
      # inside the 256 MiB of the smallest machine (KiB).
      oa_add_kingdoms_native_check(native-kingdoms-low-memory ${Python3_EXECUTABLE}
        "${CMAKE_SOURCE_DIR}/tools/check_native_low_memory.py" 262144 araking
        $<TARGET_FILE:oa-game> --game kingdoms --terrain "Abnar's Terrace" --resolution 640x480
        --match-ticks 300 --seed 1 --headless-check --skip-intro --mute)
    endif()
    # A live order around an obstacle. The picture and digest pins stay as they are.
    foreach(place IN ITEMS darien skirmish)
      oa_kingdoms_script_check(native-kingdoms-path-${place} check_native_path.py ${place}
        ${oa_headless_game} PROPERTIES TIMEOUT 600)
    endforeach()

    # Actual placement comes from the seeded pool and the filtered unit table.
    # A separate ground capture remains available before battle composition.
    set(oa_setup_path "${oa_kingdoms_checks}/skirmish")
    oa_kingdoms_expected(skirmish "${oa_setup_path}.txt")
    oa_kingdoms_headless_check(native-kingdoms-skirmish-setup "${oa_setup_path}"
      GAME --terrain "Abnar's Terrace" --match-ticks 0 --seed 7)
    oa_kingdoms_script_check(native-kingdoms-mutators check_native_mutators.py
      $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 600)
    function(oa_skirmish_replay_check mode ticks digest)
      set(path "${oa_setup_path}-${mode}")
      oa_kingdoms_expected(skirmish-${mode} "${path}.txt")
      oa_kingdoms_headless_check(native-kingdoms-skirmish-${mode} "${path}"
        CHECK --trace "${path}.oat" "${digest}"
        GAME --terrain "Abnar's Terrace" --match-ticks ${ticks} --seed 7
        --trace-digest "${path}.oat" ${ARGN})
    endfunction()
    # Each player sees its own contacts. The first radar refresh also changes
    # the visibility flags in the unit records used by the replay hashes.
    # Exercise both the autonomous builder and an explicit local move through arrival.
    oa_skirmish_replay_check(replay 100 7124993a08c9bcdd0faa077bf867bd0553d0521d053f5dddb684d358fb8e85d8)
    oa_skirmish_replay_check(move 100
      408a950d5faa405b1e35c944569b5719718f992d5076363cc54ff7cefd3b04ad --give-orders)
    # Carry the computer's first structure through completion and worker cleanup.
    oa_skirmish_replay_check(construction 1700
      c1252161fd497b825ec88b61fec69f5bc0bf9ed77e996b55964fefa1ac0b20ca)
    oa_skirmish_replay_check(production 3000
      73f72463f0cc06fb839fd01a6f0040d9698fe5d82f713f8c4dec88e357f4343d)
    oa_kingdoms_script_check(native-kingdoms-skirmish-play check_native_skirmish.py
      ${oa_headless_game} --seed 7)
    # Photo mode at both window sizes: a skirmish, a campaign and a recording.
    oa_kingdoms_script_check(native-kingdoms-photo check_native_photo.py
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 2400)
    foreach(match IN ITEMS huntress construction early-tower march defeat)
      oa_kingdoms_script_check(native-kingdoms-match-trace-${match} check_native_match_trace.py
        ${match} $<TARGET_FILE:oa-game>)
    endforeach()
    # A battle, a network match and a recording are the same wherever their players look.
    oa_kingdoms_script_check(native-kingdoms-view-skirmish check_native_view.py skirmish
      ${oa_headless_game} PROPERTIES TIMEOUT 600)
    oa_kingdoms_script_check(native-kingdoms-view-network check_native_view.py network
      ${oa_headless_game} HOSTS PROPERTIES TIMEOUT 600)
    # Openings of campaign missions beside the original game's traces.
    foreach(opening IN ITEMS sight yard effects height pose orders)
      oa_kingdoms_script_check(native-kingdoms-opening-${opening} check_native_openings.py
        ${opening} $<TARGET_FILE:oa-game>)
    endforeach()
    oa_kingdoms_script_check(native-kingdoms-skirmish-keys check_native_skirmish.py --keys
      ${oa_headless_game} --seed 7)
    oa_kingdoms_script_check(native-kingdoms-skirmish-custom-key check_native_skirmish.py
      --custom-key ${oa_headless_game} --seed 7)
    oa_kingdoms_script_check(native-kingdoms-skirmish-key-families check_native_key_families.py
      ${oa_headless_game} --seed 7)
    # The hacks of the view, off and on.
    foreach(scene IN ITEMS start mission load recording network countdown megamap health whiteboard
        chat mute names starts)
      oa_kingdoms_script_check(native-kingdoms-view-hacks-${scene} check_native_view_hacks.py
        ${scene} ${oa_headless_game} --seed 7)
    endforeach()
    oa_kingdoms_hosting_checks(native-kingdoms-view-hacks-network)
    # The hacks of buildings and moves, off and on.
    foreach(scene IN ITEMS tools factory snap kickout drawn keys load)
      oa_kingdoms_script_check(native-kingdoms-order-hacks-${scene} check_native_order_hacks.py
        ${scene} ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600)
    endforeach()
    # Game Information, the full map and Paused, in every kind of battle.
    oa_kingdoms_script_check(native-kingdoms-battle-pages check_native_battle_pages.py
      ${oa_headless_game} --seed 7)
    # Four battles, each with up to a minute to listen and six to play.
    set(oa_four_battles_limit 1700)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      set(oa_four_battles_limit 450)
    endif()
    oa_add_kingdoms_native_check(native-kingdoms-battle-pages-network ${Python3_EXECUTABLE} -u
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_battle_pages.py" --network
      ${oa_kingdoms_game} HOSTS PROPERTIES TIMEOUT ${oa_four_battles_limit})
    # A chapter's battle opens by itself under its aims, from Play, Restart and a saved battle.
    oa_kingdoms_script_check(native-kingdoms-mission-start check_native_mission_start.py
      ${oa_headless_game} --seed 7)
    # The player's key layout over the installed key table.
    oa_kingdoms_script_check(native-kingdoms-key-layouts check_native_key_layouts.py
      ${oa_headless_game} --seed 7)
    # The middle button pans the battle's view and the wheel zooms it, in each renderer.
    foreach(renderer IN ITEMS software hardware-2d full-3d)
      oa_kingdoms_script_check(native-kingdoms-camera-${renderer} check_native_camera.py
        ${renderer} ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600)
    endforeach()
    # The marks of units and orders stay in place in a zoomed or turned view, in each renderer.
    foreach(renderer IN ITEMS software hardware-2d full-3d)
      oa_kingdoms_script_check(native-kingdoms-zoom-marks-${renderer} check_native_zoom_marks.py
        ${renderer} ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 6)
    endforeach()
    # A battle is zoomed out to its whole map and back, on a small map and the largest.
    foreach(renderer IN ITEMS software hardware-2d full-3d)
      oa_kingdoms_script_check(native-kingdoms-whole-map-${renderer} check_native_whole_map.py
        ${renderer} ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600)
    endforeach()
    # The view holds still at every zoom from the nearest to the whole map.
    foreach(renderer IN ITEMS software hardware-2d full-3d)
      oa_kingdoms_script_check(native-kingdoms-still-view-${renderer} check_native_still_view.py
        ${renderer} ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 8)
    endforeach()
    # What the player looks at stays in view when the view is moved while its zoom still eases.
    oa_kingdoms_script_check(native-kingdoms-moving-view check_native_moving_view.py
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 8)
    # Escape takes back an order, then the selection, then opens the menu.
    oa_kingdoms_script_check(native-kingdoms-skirmish-escape check_native_key_families.py --escape
      ${oa_headless_game} --seed 7)
    # Each of these runs its battles together, up to four at once.
    oa_kingdoms_script_check(native-kingdoms-skirmish-console check_native_console.py
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 3)
    foreach(part commands names radar poster profile card battle stats)
      oa_kingdoms_script_check(native-kingdoms-skirmish-console-${part} check_native_console.py
        --${part} ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 3)
    endforeach()
    oa_kingdoms_script_check(native-kingdoms-skirmish-order-marks check_native_order_marks.py
      ${oa_headless_game} --seed 7)
    # The figures of a unit type, for a monarch of every side.
    oa_kingdoms_script_check(native-kingdoms-skirmish-unit-info check_native_unit_info.py
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 3)
    # Buildings queued with Shift held: each part plays its battle to the end of the queue.
    foreach(part IN ITEMS one three cancelled dies saved)
      oa_kingdoms_script_check(native-kingdoms-skirmish-queued-${part}
        check_native_queued_buildings.py --${part} ${oa_headless_game} --seed 7
        PROPERTIES TIMEOUT 600)
    endforeach()
    # Every side places a building in the unmodified game. Shift ends the placing it kept, and the
    # build buttons fade while it lasts.
    foreach(part IN ITEMS sides shift fade)
      oa_kingdoms_script_check(native-kingdoms-build-placing-${part} check_native_build_placing.py
        --${part} ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600)
    endforeach()
    # The card of the build picture under the pointer.
    oa_kingdoms_script_check(native-kingdoms-build-cards check_native_build_cards.py
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 3)
    oa_kingdoms_script_check(native-kingdoms-skirmish-build check_native_skirmish.py --build
      ${oa_headless_game} --seed 7)
    oa_kingdoms_script_check(native-kingdoms-skirmish-controls check_native_skirmish.py --controls
      ${oa_headless_game} --seed 7)
    oa_kingdoms_script_check(native-kingdoms-touch-overlays check_native_touch_overlays.py
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 4)
    # Fingers and a pad on a battle of both sizes and views: the map, nine groups, the build ring.
    oa_kingdoms_script_check(native-kingdoms-touch-map check_native_touch_map.py
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 8)
    # Play the Machine's room: colours, teams, sides, the unit limit, maps and Play.
    oa_kingdoms_script_check(native-kingdoms-battle-room check_native_battle_room.py
      ${oa_headless_game} --seed 7 HOSTS PROPERTIES TIMEOUT 600)
    # Eight seats of 1500 units, from the room. The ceiling is on private memory, which
    # repeats to 8 KiB on a machine: the most measured on a 64-bit Linux build plus 4 MiB
    # (KiB). Resident memory also counts mapped program pages, which move by 2 MiB.
    set(oa_unit_limit_ceiling 0)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT OA_SANITIZERS)
      set(oa_unit_limit_ceiling 121568)
    endif()
    oa_kingdoms_script_check(native-kingdoms-unit-limit check_native_unit_limit.py
      46a93a14242ee3bf7d6d7a7d5ca2aa10b83a418d932073db7a831f1cf2a676c9 ${oa_unit_limit_ceiling}
      ${oa_headless_game} PROPERTIES TIMEOUT 600)
    # The unit limits of a mod's profile, from the command line and in the battle room.
    oa_kingdoms_script_check(native-kingdoms-profile-units check_native_profile_units.py
      ${oa_headless_game} PROPERTIES TIMEOUT 300 PROCESSORS 4)
    # Main menu to a started skirmish, and back out of the setup, with pad buttons alone.
    oa_kingdoms_script_check(native-kingdoms-pad-menus check_native_pad_menus.py
      $<TARGET_FILE:oa-game>)
    # The mutator and brain pickers over the rooms: a skirmish plays what was
    # chosen with the pointer, and so do two machines when the host's list
    # changes with the guest already in the room.
    if(UNIX)
      oa_kingdoms_script_check(native-kingdoms-pickers check_native_pickers.py
        --scratch "${oa_kingdoms_checks}/pickers" -- ${oa_kingdoms_game}
        HOSTS PROPERTIES TIMEOUT 300 PROCESSORS 4)
    endif()
    foreach(route IN ITEMS mind-control conversion both-computers recording)
      oa_kingdoms_script_check(native-kingdoms-skirmish-${route} check_native_skirmish.py
        --${route} ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 300)
    endforeach()
    if(UNIX)
      oa_kingdoms_script_check(native-kingdoms-recording-lost check_native_recording_lost.py
        ${oa_headless_game} --seed 7 HOSTS PROPERTIES TIMEOUT 240)
    endif()
    foreach(opening IN ITEMS side-aramon side-taros side-veruna side-zhon side-creon
        map-land map-water map-largest map-iron-plague map-package)
      string(REGEX REPLACE "^(side|map)-" "" case "${opening}")
      oa_kingdoms_script_check(native-kingdoms-skirmish-${opening} check_native_sides.py ${case}
        ${oa_headless_game} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
    endforeach()
    oa_kingdoms_expected(skirmish-ticks "${oa_setup_path}-ticks.txt")
    oa_kingdoms_headless_check(native-kingdoms-skirmish-ticks "${oa_setup_path}-ticks"
      CHECK --trace "${oa_setup_path}.oat"
      d85af717e7606e68d3120563f295cd26beb9da756e297fdc64db76e47b1c796f
      --picture "${oa_setup_path}.ppm" --size 1280x960
      --sha256 037d7a0e0e498de2b9f8fd05dc9be14fcf0b859e844536c3c968cbf562ebcf6d
      GAME --terrain "Abnar's Terrace" --match-ticks 200 --seed 7
      --trace-digest "${oa_setup_path}.oat" --snapshot "${oa_setup_path}.ppm")

    # Drawing a battle steps no tick: the frozen desktop, a camera turn and a
    # ladder readback leave the trace of the headless move check above.
    set(oa_frame_digest 408a950d5faa405b1e35c944569b5719718f992d5076363cc54ff7cefd3b04ad)
    # Software smooths a finished structure while the game's AntiAlias option
    # is on, and the card does not. These scenes show one: their picture is
    # Software's with the option on, and the card is compared with it off.
    set(oa_smoothed_scenes complete product wall tower fire gate wreck)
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
      set(expected "${oa_setup_path}-frame-${report}.txt")
      oa_kingdoms_expected(skirmish-frame-${report} "${expected}")
      oa_kingdoms_headless_check(native-kingdoms-skirmish-frame-${name} "${path}" EXPECTED "${expected}"
        CHECK --picture "${path}.ppm" --size 640x480 --sha256 ${digest} ${trace_check}
        GAME --terrain "${map}" --resolution 640x480 --match-ticks ${ticks} --seed 7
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

    # The numpad, the focus ring and the hold ring, through the running game.
    foreach(size 640x480 1920x1080)
      oa_kingdoms_script_check(native-kingdoms-a11y-keys-${size} check_native_a11y_keys.py
        --native $<TARGET_FILE:oa-game> --resolution ${size}
        --pictures "${CMAKE_CURRENT_BINARY_DIR}/a11y-keys-${size}"
        PROPERTIES TIMEOUT 400)
    endforeach()

    if(OA_KINGDOMS_CORPUS_DIR)
      # While a recording plays, F1, the battle menu key, draws the playback menu over the battle.
      # These checks name no map: the recording gives its own. They play the recording made of
      # one corpus capture to tick 200, when a full state of each recorded commander has arrived.
      set(oa_playback_recording "${oa_setup_path}-playback-host.tkd")
      add_test(NAME kingdoms-playback-capture COMMAND oa-kingdoms-capture-to-recording
        "${OA_KINGDOMS_CORPUS_DIR}/captures/2026-12-12-two-client-tcp/host.pcap"
        "${oa_playback_recording}")
      set_tests_properties(kingdoms-playback-capture PROPERTIES
        FIXTURES_SETUP kingdoms-playback-capture)
      # Presses F1 and clicks where CLICK says. The run must print the battle, the
      # menu and then `events`; SHA256 pins its picture.
      function(oa_kingdoms_playback_check id events)
        cmake_parse_arguments(PARSE_ARGV 2 playback "" "SHA256" "CLICK")
        set(path "${oa_setup_path}-playback-${id}")
        set(click "")
        if(playback_CLICK)
          list(GET playback_CLICK 0 x)
          list(GET playback_CLICK 1 y)
          set(at "\"x\":${x},\"y\":${y},\"button\":\"left\"")
          set(click ",{\"kind\":\"button_down\",${at}},{\"kind\":\"button_up\",${at}}")
        endif()
        file(WRITE "${path}.json" "{\"steps\":[{\"frame\":1,\"events\":[{\"kind\":\"key_down\","
          "\"key\":\"F1\",\"scancode\":58,\"keycode\":1073741882}${click}]}]}")
        set(picture)
        if(playback_SHA256)
          set(picture --picture "${path}.ppm" --size 640x480 --sha256 ${playback_SHA256})
        endif()
        oa_kingdoms_expected(skirmish-playback "${path}-out.txt")
        oa_kingdoms_headless_check(native-kingdoms-playback-${id} "${path}"
          EXPECTED "${path}-out.txt" CHECK ${picture}
          GAME --resolution 640x480 --match-ticks 200 --seed 7 --snapshot "${path}.ppm"
          --play-demo "${oa_playback_recording}" --input-events "${path}.json"
          PROPERTIES FIXTURES_REQUIRED kingdoms-playback-capture)
      endfunction()
      # The picture is the drawn menu: grey diplomacy, the crown, and the Settings icon.
      oa_kingdoms_playback_check(menu ""
        SHA256 1aae31d0e16228bc2ed79a1e3515379556e0825e95e5b4e0e02637561d75d82c)
      # The same F1, then Resume, Stop watching, or the Settings icon.
      oa_kingdoms_playback_check(resume "OA screen battlemenusingle\n" CLICK 454 212
        SHA256 7158cee5b1825013a3ffbcf4116ed6ff372c0ed593ade131dc25185efdb49646)
      oa_kingdoms_playback_check(stop "Stop watching\nOA screen mainmenu1\n" CLICK 274 139)
      oa_kingdoms_playback_check(oa "OA screen oa_settings\n" CLICK 94 212)

      # The index pass fills the card and the timeline, and Director moves the view.
      oa_kingdoms_script_check(native-kingdoms-replay-index check_native_index.py
        --home "${oa_setup_path}-replay-index-home" ${oa_kingdoms_window}
        --converter $<TARGET_FILE:oa-kingdoms-capture-to-recording>
        -- ${oa_kingdoms_game}
        CORPUS PROPERTIES TIMEOUT 1200)

      foreach(size 640x480 1920x1080)
        foreach(kind tkd cgr1)
          set(viewer native-kingdoms-replay-viewer-${kind}-${size})
          oa_add_kingdoms_native_check(${viewer} ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_fark.py" viewer
            --native $<TARGET_FILE:oa-game> --resolution ${size} --recording ${kind})
          if(TEST ${viewer})
            set_tests_properties(${viewer} PROPERTIES TIMEOUT 300)
            if(kind STREQUAL "cgr1")
              oa_kingdoms_corpus_tests(${viewer})
            endif()
          endif()
        endforeach()
      endforeach()

      # Watching a relay log from the command line and from the Library: the menu
      # holds it, Resume goes on, and Stop watching returns to where it was started.
      oa_kingdoms_script_check(native-kingdoms-playback-relay check_native_playback.py
        --home "${oa_setup_path}-playback-relay-home" ${oa_kingdoms_window} -- ${oa_kingdoms_game}
        CORPUS PROPERTIES TIMEOUT 300)
      # The same log plays to its end with its map in the game folder. Without the map the
      # game names the file it could not find, and the Library stays open. The
      # folders link to the installation.
      if(UNIX)
        oa_kingdoms_script_check(native-kingdoms-playback-missing-map check_native_playback.py
          --home "${oa_setup_path}-playback-missing-map-home" --missing-map -- ${oa_kingdoms_game}
          CORPUS PROPERTIES TIMEOUT 180)
      endif()
      # The connection screen's Recordings button opens the Library's replays: what they
      # say of a recording, watching one and coming back to it, Watch from, Export, Keep and
      # Delete.
      oa_kingdoms_script_check(native-kingdoms-recordings check_native_recordings.py
        --home "${oa_setup_path}-recordings-home" ${oa_kingdoms_window} -- ${oa_kingdoms_game}
        CORPUS PROPERTIES TIMEOUT 300)
    endif()

    # The commander is still walking here. It reaches its destination at tick 37.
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
    oa_skirmish_frame_check("Abnar's Terrace" stationary 594
      92754632b7b33941ed22197b13c4cfd0409870bd8e51768ef639bdd26739df59
      ${oa_castle_trace}
      stationary --input-events "${oa_setup_path}-pointer.json")
    file(WRITE "${oa_setup_path}-selected.json" [=[{"show_damage":true,"select_visible":true,"steps":[]}]=])
    oa_skirmish_frame_check("Abnar's Terrace" selected 594
      6919a9fb044c47799e3f85bdb9f27bd8d7acf6d48077cae67a536d81e0be5a25
      ${oa_castle_trace} selected --input-events "${oa_setup_path}-selected.json")
    set(oa_tower_trace 4e290d11665c0193d72933f5bf64fde892241fbb11487b481c872b707ac3fd6a)
    set(oa_tower_digest bc5cb1c97ae131b664091c134323cd7513f5b0bbea01eb9d596e8f6664c6dde1)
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

    oa_skirmish_frame_check("Abnar's Terrace" complete 1100
      17efacf26397e494778856718668fe7246f609c18455c7d850b98afe72b8a0ce
      c9d531a7267ae084bcfd985fedc3ab7b1d35398442bbc2ce270495a6583ba581
      complete --input-events "${oa_setup_path}-abnar-tower.json")

    # The local monarch raises a barracks. That barracks trains a swordsman,
    # and the camera sits on the swordsman once the factory has finished it.
    file(WRITE "${oa_setup_path}-product.json"
      [=[{"random_start_locations":false,"steps":[],"view_unit":61,"moves":[{"tick":1,"slot":54,"x":33,"z":190,"build":"ARAKEEP"},{"tick":2000,"slot":22,"x":37,"z":190,"build":"ARASWORD"}]}]=])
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
    foreach(route IN ITEMS contact hover)
      oa_kingdoms_script_check(native-kingdoms-skirmish-${route} check_native_skirmish.py
        --${route} ${oa_headless_game})
    endforeach()
    oa_kingdoms_script_check(native-kingdoms-skirmish-click-orders check_native_click_orders.py
      "${oa_setup_path}-flight.json" ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600)
    # The battle's cursor in a window: the animated attack cursor the game
    # draws, frame by frame against its pinned pictures.
    oa_kingdoms_script_check(native-kingdoms-hardware-cursor check_native_hardware_cursor.py
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600)
    foreach(outcome IN ITEMS attack defeat victory)
      oa_kingdoms_script_check(native-kingdoms-skirmish-${outcome} check_native_skirmish.py
        --${outcome} "${oa_setup_path}-flight.json" ${oa_headless_game})
    endforeach()
    oa_skirmish_frame_check("Inner Circle" flight 3136
      96bc5c14fefd467fd3b622cfc6e7c3fec18b64d349ea3a7a49fb1fd70ac6d71c
      13a3116c2e4e945b0f875d6b3b520a02f6298473b05bc63d238935501913611a
      flight --input-events "${oa_setup_path}-flight.json")

    oa_skirmish_frame_check("Inner Circle" hit 3141
      b5064f154f8c96d22384bb07f181f55f60c883d9ed361a563a0f952ca7e5ea56
      26369156c191865f17f0ed065fa5020b7a8dc4d19bc3eef7b1986cd0163ea083
      hit --input-events "${oa_setup_path}-flight.json")

    file(WRITE "${oa_setup_path}-wall.json" [=[{"random_start_locations":false,"steps": [], "moves": [{"tick": 1, "x": 34, "z": 164, "slot": 54, "build": "ARAWALL"}], "view_unit": 54}]=])
    oa_skirmish_frame_check("Inner Circle" wall 240
      b5080730c4108e96c0b590afb63eb5927ff1ca298ff594a83d466ac3963e0785
      df28e1bd1798028fe410b3894dc8ec6692d35da8984b38e3dbbfb52c8b90c3f3
      wall --input-events "${oa_setup_path}-wall.json")

    file(WRITE "${oa_setup_path}-tower.json" [=[{"random_start_locations":false,"steps": [], "moves": [{"tick": 1, "x": 34, "z": 164, "slot": 54, "build": "ARAAT"}], "view_unit": 54}]=])
    oa_skirmish_frame_check("Inner Circle" tower 900
      0e33f4bc93a080158a168180553d2d958ad45a01dd893eb79489edbf876e737e
      74ce2516b9ab31a9d239b2a2b5ee17942ce102d6d2fd634d7b8a71c5f1dc3061
      tower --input-events "${oa_setup_path}-tower.json")

    file(WRITE "${oa_setup_path}-destruct.json" [=[{"random_start_locations":false,"steps":[],"moves":[{"tick":1,"slot":54,"x":34,"z":164,"build":"ARAAT"},{"tick":1200,"slot":22,"self_destruct":true}],"view_unit":54}]=])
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
      oa_kingdoms_script_check(native-kingdoms-skirmish-frame-${scene} check_native_skirmish.py
        --frame ${scene} "${orders}" ${oa_headless_game})
    endforeach()

    # One view from the first start marker, in the colours of the map's
    # kingdom. Castle reaches the top edge, Iapur Narrows the left edge of a
    # wide map.
    function(oa_kingdoms_terrain_check id map cells start view_at kingdom digest)
      set(path "${oa_kingdoms_checks}/terrain-${id}")
      set(drawn "")
      oa_kingdoms_expected(terrain "${path}.txt")
      oa_kingdoms_headless_check(native-kingdoms-terrain-${id} "${path}"
        CHECK --picture "${path}.ppm" --size 1280x960 --sha256 ${digest}
        GAME --terrain "${map}" --snapshot "${path}.ppm")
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
    set(oa_castle_environment "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy"
      "SDL_RENDER_DRIVER=software" "OA_CASTLE_CHECK=1")
    oa_kingdoms_script_check(native-kingdoms-castle-budget check_native_castle_budget.py
      -- ${oa_kingdoms_game} --headless-check --terrain Castle --match-ticks 54000 --seed 7
      --snapshot "${oa_castle_budget}.ppm" --preferences-file "${oa_castle_budget}.conf"
      PROPERTIES TIMEOUT 1800 ENVIRONMENT "${oa_castle_environment}"
      PASS_REGULAR_EXPRESSION
        "Castle budget: peak [0-9]+ slowest [0-9]+ units [0-9]+ cache [0-9]+/4096 evict [1-9][0-9]* pool 500"
      FAIL_REGULAR_EXPRESSION "Castle budget exceeded;Castle picture mismatch")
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

    # The checks of one battle in every renderer.
    set(oa_battle_snapshot PROPERTIES LABELS kingdoms-battle-snapshots)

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
        string(CONCAT ladder
          "Blend rule: outside it 0 opaque, 0 blended and N mesh pixels of N, 0 on a seam.\n"
          "Renderer ladder: full-3d, 0 pixels outside the blend rule.\n")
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
        list(APPEND battle_outputs "${battle}-${index}.txt")
      endforeach()
      # The rotated view checks its desktop and its reset against Software.
      oa_kingdoms_headless_check(native-kingdoms-${scene}-${mode} "${battle}"
        EXPECTED ${battle_outputs}
        CHECK --picture "${battle}.ppm" --size 640x480 ${battle_digest}
        --trace "${battle}.oat" "${trace}"
        GAME --terrain "${map}" --resolution 640x480 --match-ticks ${ticks} --seed 7
        ${ARGN} --trace-digest "${battle}.oat" --renderer=${renderer} ${check}
        --snapshot "${battle}.ppm"
        ${oa_battle_snapshot})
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
        set(map "Abnar's Terrace")
        set(cells 288x224)
        set(start 37,190)
        set(view_at 0,2560)
        set(kingdom veruna)
        set(drawn "Renderer: ${renderer} (${backend})\n${card}${turn}${ladder}")
        oa_kingdoms_expected(terrain "${expected}")
        list(APPEND outputs "${expected}")
      endforeach()
      set(backends ${ARGN})
      if(NOT turn)
        oa_kingdoms_script_check(native-kingdoms-play-${mode} check_native_battle.py play
          ${renderer} ${backends} ${oa_headless_game} ${oa_battle_snapshot})
      else()
        oa_kingdoms_script_check(native-kingdoms-tall-${mode} check_native_battle.py tall
          ${renderer} ${oa_headless_game})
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
      set(scenes aramon taros factory factory-late siege duel remains ruins lightning burst
        victory defeat victory-close defeat-close alkhest
        darien darien-selection darien-shots darien-death darien-wreck)
      # The king's lightning in flight: a bolt on the screen, which the turned
      # view draws too. Full 3D from above does not carry it yet. The card's
      # lines lie up to a pixel off the device's, and where the three colours
      # of a bolt cross, two pixels of this frame fall outside the blend rule.
      if(NOT mode MATCHES "3d" OR mode MATCHES "-turned$")
        list(APPEND scenes bolt)
      endif()
      # Blood drawn and landed through the same encounter, and none with the
      # option off. One renderer carries them: every renderer draws the
      # points the shots scene pins.
      if(mode STREQUAL "software")
        list(APPEND scenes darien-blood darien-shots-off)
      endif()
      foreach(scene IN LISTS scenes)
        oa_kingdoms_script_check(native-kingdoms-${scene}-${mode} check_native_battle.py ${scene}
          "${oa_setup_path}" ${renderer} ${check} ${backends} -- ${oa_headless_game}
          ${oa_battle_snapshot})
      endforeach()
      # The standard hacks that change the rules, at their baseline: the unmodified battle.
      if(mode STREQUAL "software")
        oa_kingdoms_script_check(native-kingdoms-rule-hacks-baseline check_native_rule_hacks.py
          baseline darien-wreck "${oa_setup_path}" ${renderer} ${check} ${backends}
          -- ${oa_headless_game} ${oa_battle_snapshot})
      endif()
      oa_kingdoms_headless_check(native-kingdoms-renderer-${mode} "${path}" EXPECTED ${outputs}
        CHECK --picture "${path}.ppm" --size 1280x960 ${digest}
        GAME --terrain "Abnar's Terrace" --renderer=${renderer} ${check} --snapshot "${path}.ppm")
    endfunction()
    oa_kingdoms_ground_renderer(software "software")
    oa_kingdoms_ground_renderer(hardware-2d "SDL software texture")
    oa_kingdoms_ground_renderer(full-3d "SDL software card executor")
    oa_kingdoms_ground_renderer(full-3d-turned "live GPU" "CPU depth fallback")

    oa_kingdoms_script_check(native-kingdoms-card-fidelity check_native_card_fidelity.py
      $<TARGET_FILE:oa-game> "${oa_setup_path}" PROPERTIES TIMEOUT 300)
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
    oa_kingdoms_script_check(native-kingdoms-pack-models check_native_pack_models.py card
      ${oa_pack_models_memory} ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 3)
    # Bright colours of a pack's, in the light, as Software shows them.
    oa_kingdoms_script_check(native-kingdoms-pack-models-bright check_native_pack_models.py bright
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 3)
    # The same lodestones as Software and Hardware 2D draw them, and a zombie
    # a pack gives a model of, in the ice.
    oa_kingdoms_script_check(native-kingdoms-pack-models-processor check_native_pack_models.py
      processor ${oa_pack_models_memory} ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600
      PROCESSORS 3)
    # And each owner's finished one as the turned view draws it, with the
    # pack's own pictures.
    oa_kingdoms_script_check(native-kingdoms-pack-models-turned check_native_pack_models.py turned
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 3)
    oa_kingdoms_script_check(native-kingdoms-pack-models-ice check_native_pack_models.py ice
      $<TARGET_FILE:oa-tool> ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 3)
    # In Full 3D: the zombie in the ice, a lodestone about to be placed, and
    # the pieces of a zombie blown apart, which stay the game's own.
    oa_kingdoms_script_check(native-kingdoms-pack-models-scenes check_native_pack_models.py scenes
      $<TARGET_FILE:oa-tool> ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 600 PROCESSORS 3)
    # A pack's pictures of a unit's skin, a flame and the whole map in a Full
    # 3D battle, from above and turned. Software and Hardware 2D show none,
    # the match is the same with the pack, and the frame without the pack
    # comes back once it is removed.
    oa_kingdoms_script_check(native-kingdoms-packs check_native_packs.py card
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 300 PROCESSORS 3 SKIP_RETURN_CODE 77)
    oa_kingdoms_script_check(native-kingdoms-packs-turned check_native_packs.py turned
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 300 PROCESSORS 3 SKIP_RETURN_CODE 77)
    # The pack's sun for the map on a unit in both views, and, where SDL
    # reaches a graphics device, its shadows on the turned ground. Where the
    # build compiles shaders as well, the pack's unit shader and the reference
    # shader Predator Cloak in both views.
    foreach(part IN ITEMS sun shadows shader)
      oa_kingdoms_script_check(native-kingdoms-packs-${part} check_native_packs.py ${part}
        ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 300 PROCESSORS 3 SKIP_RETURN_CODE 77)
    endforeach()
    oa_kingdoms_script_check(native-kingdoms-packs-cloak check_native_packs.py cloak
      $<TARGET_FILE:oa-tool> ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 300 PROCESSORS 3
      SKIP_RETURN_CODE 77)
    # A pack's sun on the first battle from the menu, none from a pack turned
    # off in an earlier run, and either switched during the battle.
    oa_kingdoms_script_check(native-kingdoms-packs-sun-switch check_native_packs.py sun-switch
      ${oa_headless_game} --seed 7 PROPERTIES TIMEOUT 300 PROCESSORS 3 SKIP_RETURN_CODE 77)
    # A battle at Enhanced anti-aliasing 2x and 4x, from above, zoomed out and
    # turned: the card's picture, reduced from the level's samples, against
    # Software's and against the same view at 8x, and no seam along a tile's edge.
    oa_kingdoms_script_check(native-kingdoms-aa check_native_aa.py $<TARGET_FILE:oa-game>
      "${oa_setup_path}" PROPERTIES TIMEOUT 600 PROCESSORS 5)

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
      oa_kingdoms_script_check(native-kingdoms-enhanced-models-${scene}
        check_native_enhanced_models.py pictures $<TARGET_FILE:oa-game> --scene ${scene}
        ${oa_enhanced_options} ENHANCED_MODELS PROPERTIES TIMEOUT 900 PROCESSORS 4)
    endforeach()
    foreach(part IN ITEMS match saved)
      oa_kingdoms_script_check(native-kingdoms-enhanced-models-${part}
        check_native_enhanced_models.py ${part} $<TARGET_FILE:oa-game>
        ENHANCED_MODELS PROPERTIES TIMEOUT 900 PROCESSORS 4)
    endforeach()

    function(oa_kingdoms_terrain_refusal id status message)
      set(path "${oa_kingdoms_checks}/terrain-${id}")
      file(WRITE "${path}.txt" "${message}\n")
      oa_kingdoms_script_check(native-kingdoms-terrain-${id} check_native_start.py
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
    oa_kingdoms_script_check(native-kingdoms-terrain-no-snapshot check_native_start.py
      --status 2 --stderr "${oa_kingdoms_checks}/terrain-usage.txt"
      --home "${oa_kingdoms_checks}/terrain-no-snapshot-home" ${oa_kingdoms_window}
      -- ${oa_kingdoms_game} --headless-check --terrain Castle)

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
      string(REPLACE ";" "" events "${check_OUTPUT}")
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
        set(expect --picture "${shot}" --size 640x480 ${oa_kingdoms_version_band} --sha256 ${picture})
      endif()
      if(check_HEADLESS)
        set(run --headless-check)
        set(presented "not presented: this run has no window")
      else()
        set(run)
        set(presented "presented in the window")
      endif()
      oa_kingdoms_expected(main-menu "${oa_kingdoms_checks}/${name}.txt")
      if(name STREQUAL "menu-adventure")
        list(APPEND expect --campaign-route)
      endif()
      oa_kingdoms_script_check(native-kingdoms-${name} check_native_start.py --status 0
        --stdout "${oa_kingdoms_checks}/${name}.txt" --home "${oa_kingdoms_checks}/${name}-home"
        ${oa_kingdoms_window} ${expect}
        -- ${oa_kingdoms_game} ${run} --frames ${frames}
        --snapshot "${shot}" --input-events "${input}" ${check_ARGS} PROPERTIES TIMEOUT 120)
    endfunction()
    set(oa_kingdoms_capture_pointer
      "{\"frame\": 2, \"events\": [{\"kind\": \"pointer_move\", \"x\": 1, \"y\": 0}]}")
    oa_kingdoms_input_check(menu-pointer 2 16c5ccd848278193ec5d8e8b78e6b63ae3b689129e7083dc3425c7d45071c317 STEPS "${oa_kingdoms_capture_pointer}")
    oa_kingdoms_input_check(menu-pointer-headless 2 16c5ccd848278193ec5d8e8b78e6b63ae3b689129e7083dc3425c7d45071c317
      STEPS "${oa_kingdoms_capture_pointer}" HEADLESS)
    foreach(hover IN ITEMS
        "options:553:434:656b5a773757bac90ca64cb238bba837509878f02d7495df6a30a3b0b77587da"
        "exit:87:432:4dcf58fe1ade034fda11e6c9f11cea54445cb65880228d555c2f154d219723c3"
        "play-computer:121:298:37a726e928fff2a29e07ccbbe8dc898f681a9984deaebd35a2a6fa01c62a4afc"
        "play-story:320:300:8666875e23a87a5066e4dcb63bedb07f66a543ead8bc4bd71d1e2dd9d76d93d2"
        "play-player:518:300:51e4b6d3752d3c39826a10cadcc90e9c462f98f15b26852005a96e310be256c0"
        "credits:159:107:f63870cf5e4cf2467478f3bcdd1c3b9c2b46004f75a9c4c4942406014a763676")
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
    oa_kingdoms_input_check(menu-exit-pressed 3 e51b36ac83f92f4c024b1a94450143d54ef4fbfa3e3d974ed7fa4cad38bf19e9 STEPS
      "${oa_kingdoms_onto_exit}, {\"frame\": 2, \"events\": [{\"kind\": \"button_down\"}]}")
    oa_kingdoms_input_check(menu-exit-dragged-off 5 280d22a810201c562c1f949b5f8c1b724b809168bf0304bd573e6af7d48113c3 STEPS
      "${oa_kingdoms_onto_exit}, {\"frame\": 2, \"events\": [{\"kind\": \"button_down\"}]}, "
      "{\"frame\": 3, \"events\": [{\"kind\": \"pointer_move\", \"x\": 300, \"y\": 300}]}, "
      "{\"frame\": 4, \"events\": [{\"kind\": \"button_up\"}]}")
    # A named preferences file keeps the original game's Escape: the player's own
    # file opens the pause menu's preview instead (docs/settings.md).
    file(WRITE "${oa_kingdoms_checks}/menu-escape.conf" "open-annihilation-preferences 1\n"
      "\"open-annihilation.update-check\" \"never\"\n"
      "\"open-annihilation.content-updates\" \"never\"\n")
    oa_kingdoms_input_check(menu-escape 3 4dcf58fe1ade034fda11e6c9f11cea54445cb65880228d555c2f154d219723c3
      ARGS --preferences-file "${oa_kingdoms_checks}/menu-escape.conf" STEPS
      "${oa_kingdoms_onto_exit}, {\"frame\": 2, \"events\": [{\"kind\": \"key_down\", "
      "\"scancode\": 41, \"keycode\": 27}, {\"kind\": \"key_up\", \"scancode\": 41, "
      "\"keycode\": 27}]}")
    oa_kingdoms_input_check(menu-options-cancel 6 22a6ee9e6ffff2b6ece4101bf04950186af16722d11fd27696c35b4b3926169a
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
        "options:2:553:434:209fa573877e08a9a9ded28cb185278bf252af901b2beea9673e8a7d780d7a86"
        "soundoptions:3:355:125:c151bf7c2dacd7bf31c8183dcbe315aa7a75fec2586a8c1f25fdfa564ba3ad0b"
        "musicoptions:4:275:125:22ec0015f7f7ba15f5b10a40fd7404c052508a77a7fdd47e88b4b06bc398d37f"
        "interfaceoptions:5:210:125:209fa573877e08a9a9ded28cb185278bf252af901b2beea9673e8a7d780d7a86"
        "visualoptions:6:425:125:4cc6f153fa02c782e5b82ba4fbda46d4aa6fd5431cf865aaf7acd00e8c9646bd")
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
    oa_kingdoms_input_check(menu-options 10 22a6ee9e6ffff2b6ece4101bf04950186af16722d11fd27696c35b4b3926169a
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
    oa_kingdoms_input_check(menu-pause-options 10 22a6ee9e6ffff2b6ece4101bf04950186af16722d11fd27696c35b4b3926169a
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
    oa_kingdoms_input_check(menu-options-return 6 22a6ee9e6ffff2b6ece4101bf04950186af16722d11fd27696c35b4b3926169a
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
    oa_kingdoms_input_check(menu-adventure 13 16c5ccd848278193ec5d8e8b78e6b63ae3b689129e7083dc3425c7d45071c317 HEADLESS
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
    oa_kingdoms_input_check(menu-exit-click-headless 10 4dcf58fe1ade034fda11e6c9f11cea54445cb65880228d555c2f154d219723c3
      OUTPUT "Exit was clicked: the game ends.\n"
      STEPS "${oa_kingdoms_onto_exit}, {\"frame\": 2, \"events\": [{\"kind\": \"button_down\"}]}, "
      "{\"frame\": 3, \"events\": [{\"kind\": \"button_up\"}]}" HEADLESS)
    # An explicit game locks Play. A remembered one can actually switch.
    oa_kingdoms_script_check(native-kingdoms-settings check_native_switch.py $<TARGET_FILE:oa-game>
      --locked PROPERTIES TIMEOUT 360)
    oa_both_games_script_check(native-games-kingdoms-switch check_native_switch.py
      $<TARGET_FILE:oa-game> PROPERTIES TIMEOUT 360
      ENVIRONMENT "OA_KINGDOMS_DEMO_DIR=${oa_kingdoms_demo}")
    # Total Annihilation copied alone, with Kingdoms or from Kingdoms' Library has its expansions.
    foreach(way IN ITEMS alone both added)
      oa_both_games_script_check(native-games-expansions-${way} check_native_added_expansions.py
        $<TARGET_FILE:oa-game> ${way} PROPERTIES TIMEOUT 360)
    endforeach()
  endif()
endif()
