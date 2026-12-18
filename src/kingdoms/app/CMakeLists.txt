# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms game runtime: the options it honours, the archive mount, the
# main menu, its background picture and its controls drawn into the frame and
# presented in a window through the shell's renderer host, the extension
# table, and what this start cannot do. It registers its start, so
# open-annihilation --game kingdoms runs it (cmake/OaGameStarts.cmake). A
# build without the platform layer opens no window (src/window_none.cpp).
if(OA_BUILD_PLATFORM)
  add_library(oa-kingdoms-app src/app.cpp src/extensions.cpp src/menu_controls.cpp
    src/demo.cpp src/menu_input.cpp src/input_script.cpp src/window.cpp)
else()
  add_library(oa-kingdoms-app src/app.cpp src/extensions.cpp src/menu_controls.cpp
    src/demo.cpp src/menu_input.cpp src/input_script.cpp src/window_none.cpp)
endif()
target_sources(oa-kingdoms-app PRIVATE src/game_sound.cpp src/menu_panels.cpp src/lan.cpp src/campaign.cpp src/campaign_restore.cpp src/campaign_save.cpp src/cinema.cpp src/loading.cpp src/terrain.cpp src/skirmish.cpp src/match_terrain.cpp
  src/saved_units.cpp src/gauge_images.cpp src/seat_picture.cpp src/match_types.cpp src/match_motion.cpp src/match_trace.cpp
  src/match_display.cpp src/match_picture.cpp src/match_walk.cpp src/match_keys.cpp src/map_features.cpp src/match_shroud.cpp src/match_radar.cpp)
target_sources(oa-kingdoms-app PRIVATE src/match_end.cpp src/result_room.cpp)
add_library(oa::kingdoms::app ALIAS oa-kingdoms-app)
target_include_directories(oa-kingdoms-app PUBLIC include)
target_link_libraries(oa-kingdoms-app PUBLIC oa-app-shell-game oa-data-mutators oa-formats-hpi oa-formats-gui
  oa-kingdoms-ui-gui oa-kingdoms-ui-screens-skirmish oa-kingdoms-ui-screens-mainmenu
  oa-kingdoms-ui-text
  PRIVATE oa-formats-tsf oa-formats-jpeg oa-platform-shims oa-platform-preferences
  oa-options oa-ui-key-bindings oa-ui-settings oa-ui-engine-settings oa-kingdoms-ui-shell oa-kingdoms-present-output oa-kingdoms-present-surface
  oa-formats-gaf oa-formats-fnt oa-kingdoms-present-palette oa-present-drawing oa-kingdoms-present-blit
  oa-kingdoms-ui-screens-ingame-menus
  oa-app-automation-input oa-formats-json oa-base-threads oa-kingdoms-core-ui
  oa-kingdoms-ui-screens-multiplayer oa-app-shell-user-folder
  oa-kingdoms-ui-frontend oa-kingdoms-netgame-lobby oa-kingdoms-ui-text oa-formats-ota oa-formats-tnt oa::formats::tdf
  oa-kingdoms-ui-screens-loadsave
  oa-kingdoms-platform oa-kingdoms-data-campaign oa-kingdoms-data-languages
  oa-kingdoms-data-campaign-runtime oa-data-campaign-file oa-kingdoms-data-persist oa-data-saves
  oa-data-mutator-library
  oa-app-shell-script-save
  oa-kingdoms-ui-screens-endgame
  oa-kingdoms-ui-screens-movies oa-audio-output
  oa-kingdoms-ui-screens-dialogs
  oa-kingdoms-ui-screens-campaign
  oa-kingdoms-ui-screens-options oa-kingdoms-ui-ingame-menus
  oa-kingdoms-data-defs-ai oa-kingdoms-data-defs-canbuild oa-kingdoms-data-defs-movement
  oa-kingdoms-present-terrain oa-kingdoms-present-terrain-cache
  oa-formats-palette-sets oa-kingdoms-data-defs-sides
  oa-kingdoms-data-defs-units oa-kingdoms-data-defs-features oa-kingdoms-sim-core
  oa-kingdoms-ui-hud oa-kingdoms-ui-screens-hud
  oa-kingdoms-ui-console oa-kingdoms-data-defs-sounds oa-kingdoms-audio-music
  oa-kingdoms-present-effects oa-kingdoms-data-defs-effects oa-kingdoms-audio-sound
  oa::sim::ai_shared oa::sim::particles_shared oa-base-geometry oa-base-game-math oa-kingdoms-sim-health
  oa-base-text oa-kingdoms-present-model oa-kingdoms-sim-orders oa-kingdoms-sim-movement
  oa-kingdoms-present-view oa-kingdoms-sim-combat oa-kingdoms-sim-script
  oa-kingdoms-media-video oa-kingdoms-sim-map oa-kingdoms-sim-scenario oa-kingdoms-sim-economy
  oa-kingdoms-netgame-lobby oa-kingdoms-netgame-records oa-kingdoms-netgame-match-status
  oa-kingdoms-netgame-session
  oa-netgame-socket oa-kingdoms-netgame-transport oa-kingdoms-core-net oa-kingdoms-sim-ai
  oa::data::mission_bind oa-base-sha256 oa-base-bytes oa-sim-trace-stream
  oa-kingdoms-sim-features-placement oa-kingdoms-present-core oa-sim-occupancy-shared oa-sim-sight oa-sim-feature-lists oa-kingdoms-sim-visibility
  oa-data-limits)
if(OA_BUILD_PLATFORM)
  target_sources(oa-kingdoms-app PRIVATE src/score.cpp)
  target_compile_definitions(oa-kingdoms-app PRIVATE OA_KINGDOMS_AUDIO)
  target_link_libraries(oa-kingdoms-app PRIVATE oa-audio-sdl oa-kingdoms-data-defs-misc
    oa-app-shell-render-host oa-ui-engine-settings oa-app-shell-folder-open oa-app-shell-user-folder
    oa-platform-display-modes-sdl oa-platform-render-probe oa-app-automation-device-events oa-platform-screen-reader
    oa-ui-kit SDL3::SDL3)
endif()
target_compile_features(oa-kingdoms-app PUBLIC cxx_std_20)
target_compile_definitions(oa-kingdoms-app PRIVATE "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\"")
oa_add_game_start(kingdoms LIBRARY oa-kingdoms-app
  START oa::kingdoms::app::start_from_command_line HEADER oa/kingdoms/app/start.hpp)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-app-map-side-test tests/map_side_test.cpp)
  target_include_directories(oa-kingdoms-app-map-side-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-map-side-test PRIVATE oa-kingdoms-app oa-data-limits
    oa-kingdoms-sim-scenario oa-kingdoms-sim-features-placement oa-kingdoms-present-core
    oa-formats-tnt oa-kingdoms-data-defs-features oa-test-support)
  add_test(NAME kingdoms-app-map-side COMMAND oa-kingdoms-app-map-side-test)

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
    oa-app-automation-input oa-ui-key-bindings oa-ui-settings oa-platform-display-modes
    oa-platform-shims oa-platform-preferences oa-kingdoms-present-surface oa-base-bytes
    oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-app-match-mutators-data COMMAND oa-kingdoms-app-match-mutators-test)
  oa_kingdoms_game_data_tests(kingdoms-app-match-mutators-data)
  set_tests_properties(kingdoms-app-match-mutators-data PROPERTIES TIMEOUT 900)
  set_property(TEST kingdoms-app-match-mutators-data APPEND PROPERTY ENVIRONMENT
    "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")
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

  add_executable(oa-kingdoms-app-match-motion-test tests/match_motion_test.cpp)
  target_include_directories(oa-kingdoms-app-match-motion-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-motion-test PRIVATE oa-kingdoms-app oa-kingdoms-platform
    oa-formats-ota oa-formats-tnt oa-kingdoms-ui-frontend oa-kingdoms-sim-scenario
    oa-kingdoms-sim-core oa-kingdoms-sim-ai oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-app-match-motion COMMAND oa-kingdoms-app-match-motion-test)
  add_executable(oa-kingdoms-app-match-trace-test tests/match_trace_test.cpp)
  target_include_directories(oa-kingdoms-app-match-trace-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-trace-test PRIVATE oa-kingdoms-app
    oa-kingdoms-sim-combat oa-base-bytes oa-test-support oa-options)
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
  add_executable(oa-kingdoms-app-match-radar-test tests/match_radar_test.cpp)
  target_include_directories(oa-kingdoms-app-match-radar-test PRIVATE src)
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

  add_executable(oa-kingdoms-app-battle-picture-test tests/battle_picture_test.cpp)
  target_include_directories(oa-kingdoms-app-battle-picture-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-battle-picture-test PRIVATE oa-kingdoms-app oa-app-automation-input
    oa-base-sha256 oa-kingdoms-data-defs-effects oa-kingdoms-present-surface oa-ui-key-bindings
    oa-formats-ota oa-formats-tnt oa-kingdoms-core-game oa-kingdoms-core-unit oa-kingdoms-platform
    oa-kingdoms-sim-scenario oa-formats-hpi oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-app-battle-picture-data COMMAND oa-kingdoms-app-battle-picture-test)
  oa_kingdoms_game_data_tests(kingdoms-app-battle-picture-data)

  add_executable(oa-kingdoms-app-resume-match-test tests/resume_match_test.cpp)
  target_include_directories(oa-kingdoms-app-resume-match-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-resume-match-test PRIVATE oa-kingdoms-app
    oa-kingdoms-ui-frontend oa-kingdoms-ui-gui oa-kingdoms-ui-screens-campaign
    oa-kingdoms-ui-screens-loadsave oa-kingdoms-ui-screens-multiplayer
    oa-kingdoms-ui-screens-options oa-kingdoms-ui-screens-ingame-menus
    oa-kingdoms-ui-screens-dialogs oa-kingdoms-ui-screens-movies oa-kingdoms-ui-shell
    oa-kingdoms-data-campaign oa-data-campaign-file oa-kingdoms-sim-scenario
    oa-kingdoms-sim-ai oa-kingdoms-sim-map oa-kingdoms-data-persist oa-data-save-bank
    oa-formats-gui oa-formats-hpi oa-formats-ota oa-formats-tnt oa-audio-output
    oa-app-automation-input oa-ui-key-bindings oa-ui-settings oa-platform-display-modes
    oa-platform-shims oa-platform-preferences oa-kingdoms-present-surface oa-base-bytes
    oa-sim-trace-stream oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-app-resume-match-data COMMAND oa-kingdoms-app-resume-match-test)
  oa_kingdoms_game_data_tests(kingdoms-app-resume-match-data)
  set_tests_properties(kingdoms-app-resume-match-data PROPERTIES TIMEOUT 900)

  add_executable(oa-kingdoms-app-match-shroud-test tests/match_shroud_test.cpp)
  target_include_directories(oa-kingdoms-app-match-shroud-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-match-shroud-test PRIVATE oa-kingdoms-app
    oa-kingdoms-sim-visibility oa-test-support oa-options)
  add_test(NAME kingdoms-app-match-shroud COMMAND oa-kingdoms-app-match-shroud-test)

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
    # start_from_command_line pulls the shell renderer. Its pattern picture is a
    # separate archive, so the linker has to see the two together.
    target_link_libraries(oa-kingdoms-app-match-mutators-test PRIVATE
      "$<LINK_GROUP:RESCAN,oa-app-shell-render-host,oa-app-render-pattern>")
  endif()
  add_executable(oa-kingdoms-app-test tests/runtime_test.cpp)
  target_link_libraries(oa-kingdoms-app-test PRIVATE oa-kingdoms-app oa-kingdoms-ui-gui oa-formats-hpi oa-test-support oa-ui-settings oa-platform-preferences
    oa-kingdoms-present-output oa-kingdoms-present-surface oa-platform-shims oa-platform-display-modes
    ${oa_kingdoms_app_test_pattern} oa-options oa-app-automation-input oa-formats-gui oa-test-game-data)
  add_test(NAME kingdoms-app COMMAND oa-kingdoms-app-test)
  add_test(NAME kingdoms-app-options-artwork COMMAND oa-kingdoms-app-test --data)
  oa_kingdoms_game_data_tests(kingdoms-app-options-artwork)
  # With the platform layer, the stand-in menu is also presented in a window
  # on SDL's dummy video driver and its software renderer, and the window
  # itself is tested: what it presents, read back from its renderer, its
  # texture filled again only when needed, its bars and its events.
  if(OA_BUILD_PLATFORM)
    target_compile_definitions(oa-kingdoms-app-test PRIVATE OA_KINGDOMS_TEST_WINDOW=1)
    target_include_directories(oa-kingdoms-app-test PRIVATE src)
    target_link_libraries(oa-kingdoms-app-test PRIVATE SDL3::SDL3 oa-kingdoms-ui-screens-skirmish
      oa-kingdoms-ui-screens-movies oa-audio-output oa-app-shell-folder-open
      oa-app-shell-user-folder)
    set_tests_properties(kingdoms-app PROPERTIES
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
  endif()

  # Menu pictures, font loading and how many frames a run draws.
  add_executable(oa-kingdoms-app-controls-test tests/controls_test.cpp)
  target_include_directories(oa-kingdoms-app-controls-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-controls-test PRIVATE oa-kingdoms-app oa-formats-hpi
    oa-formats-gui oa-kingdoms-core-ui oa-kingdoms-present-surface oa-test-support
    ${oa_kingdoms_app_test_pattern} oa-options)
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

  add_executable(oa-kingdoms-app-input-test tests/menu_input_test.cpp)
  target_include_directories(oa-kingdoms-app-input-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-input-test PRIVATE oa-kingdoms-app oa-kingdoms-ui-gui oa-kingdoms-ui-screens-campaign oa-kingdoms-platform oa-kingdoms-data-campaign oa-kingdoms-sim-scenario oa-formats-tdf oa-formats-gui oa-platform-preferences
    oa-kingdoms-present-surface oa-ui-key-bindings oa-kingdoms-audio-music oa-formats-hpi oa-formats-ota oa-formats-tnt oa-kingdoms-netgame-lobby oa-kingdoms-ui-frontend oa-data-languages
    oa-kingdoms-core-game oa-kingdoms-core-net oa-kingdoms-netgame-transport
    oa-app-automation-input oa-ui-settings oa-test-support ${oa_kingdoms_app_test_pattern} oa-options)
  add_test(NAME kingdoms-app-input COMMAND oa-kingdoms-app-input-test)

  add_executable(oa-kingdoms-app-dialogs-test tests/dialogs_test.cpp)
  target_include_directories(oa-kingdoms-app-dialogs-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-dialogs-test PRIVATE oa-kingdoms-app
    oa-kingdoms-platform oa-kingdoms-ui-screens-loadsave oa-platform-display-modes
    oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-screens-options
    oa-kingdoms-ui-screens-ingame-menus
    oa-kingdoms-ui-screens-dialogs oa-app-automation-input oa-formats-gui oa-formats-hpi
    oa-kingdoms-ui-screens-movies oa-audio-output oa-ui-key-bindings oa-ui-settings
    oa-kingdoms-ui-shell oa-platform-shims oa-platform-preferences oa-base-bytes
    oa-test-game-data oa-test-support ${oa_kingdoms_app_test_pattern} oa-options)
  add_test(NAME kingdoms-app-dialogs-data COMMAND oa-kingdoms-app-dialogs-test)
  oa_kingdoms_game_data_tests(kingdoms-app-dialogs-data)
  set_tests_properties(kingdoms-app-dialogs-data PROPERTIES TIMEOUT 180)

  add_executable(oa-kingdoms-app-finish-test tests/finish_test.cpp)
  target_include_directories(oa-kingdoms-app-finish-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-finish-test PRIVATE oa-kingdoms-app oa-kingdoms-ui-gui
    oa-kingdoms-ui-screens-endgame oa-kingdoms-ui-screens-loadsave
    oa-kingdoms-ui-screens-loadsave-test-bank oa-platform-display-modes
    oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-screens-options
    oa-kingdoms-ui-screens-ingame-menus oa-kingdoms-ui-screens-dialogs
    oa-kingdoms-ui-screens-movies oa-kingdoms-sim-scenario oa-formats-ota oa-formats-tnt oa-formats-hpi
    oa-formats-gui oa-audio-output oa-app-automation-input oa-ui-key-bindings oa-ui-settings oa-kingdoms-ui-shell
    oa-platform-shims oa-platform-preferences oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  add_test(NAME kingdoms-app-finish COMMAND oa-kingdoms-app-finish-test)
  add_test(NAME kingdoms-app-finish-data COMMAND oa-kingdoms-app-finish-test --data)
  oa_kingdoms_game_data_tests(kingdoms-app-finish-data)
  set_tests_properties(kingdoms-app-finish-data PROPERTIES TIMEOUT 180)

  # The extension table's test. It is added here, with the app, because the
  # table is part of this target.
  add_executable(oa-kingdoms-app-extension-test tests/extension_table_test.cpp)
  target_link_libraries(oa-kingdoms-app-extension-test PRIVATE oa-kingdoms-app oa-test-support oa-platform-shims
    oa-options)
  add_test(NAME kingdoms-app-extension COMMAND oa-kingdoms-app-extension-test)

  add_executable(oa-kingdoms-app-data-test tests/install_test.cpp)
  target_include_directories(oa-kingdoms-app-data-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-data-test PRIVATE oa-kingdoms-app oa-kingdoms-ui-gui oa-formats-hpi
    oa-kingdoms-ui-screens-skirmish oa-formats-ota oa-formats-tnt
    oa-kingdoms-ui-screens-options
    oa-kingdoms-ui-screens-campaign oa-kingdoms-data-campaign oa-kingdoms-sim-scenario oa-base-sha256 oa-kingdoms-platform
    oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  target_link_libraries(oa-kingdoms-app-data-test PRIVATE oa-kingdoms-ui-screens-movies
    oa-kingdoms-ui-screens-multiplayer
    oa-kingdoms-ui-screens-ingame-menus
    oa-kingdoms-ui-screens-loadsave
    oa-formats-gui oa-audio-output oa-kingdoms-audio-music oa-app-automation-input oa-ui-key-bindings
    oa-ui-settings oa-kingdoms-ui-shell oa-kingdoms-ui-screens-dialogs
    oa-platform-shims oa-platform-preferences oa-base-bytes oa-kingdoms-data-languages)
  add_test(NAME kingdoms-app-data COMMAND oa-kingdoms-app-data-test)
  oa_kingdoms_game_data_tests(kingdoms-app-data)
  set_tests_properties(kingdoms-app-data PROPERTIES TIMEOUT 180)
  if(OA_BUILD_PLATFORM)
    add_executable(oa-kingdoms-app-sound-test tests/game_sound_test.cpp)
    target_include_directories(oa-kingdoms-app-sound-test PRIVATE src)
    target_link_libraries(oa-kingdoms-app-sound-test PRIVATE oa-kingdoms-app oa-kingdoms-ui-gui oa-audio-sdl ${oa_kingdoms_app_test_pattern}
      oa-kingdoms-ui-screens-skirmish
      oa-kingdoms-ui-screens-dialogs
      oa-kingdoms-ui-screens-multiplayer
      oa-kingdoms-ui-screens-options oa-platform-display-modes
      oa-kingdoms-audio-sound oa-kingdoms-audio-music oa-kingdoms-platform oa-platform-preferences
      oa-kingdoms-ui-screens-ingame-menus
      oa-kingdoms-ui-screens-loadsave
      oa-kingdoms-ui-screens-movies oa-formats-gui oa-app-automation-input oa-ui-key-bindings
      oa-ui-settings oa-ui-engine-settings oa-kingdoms-ui-shell oa-platform-shims oa-test-support oa-test-game-data oa-options)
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
    oa-test-support oa-test-game-data oa-options oa-ui-settings)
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
    foreach(order crossing formation outpost scenery)
      oa_add_kingdoms_game_data_test(kingdoms-app-campaign-${order}-data
        ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_campaign_orders.py"
        $<TARGET_FILE:oa-kingdoms-app-data-test> ${order})
      set_tests_properties(kingdoms-app-campaign-${order}-data PROPERTIES TIMEOUT 180)
    endforeach()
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
      "OA button oa.library Library / Games 542,60 44x44\n"
      "OA button oa.settings Open Annihilation settings 590,60 44x44\n"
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
      --size 640x480 --sha256 0cc1a397ba604b9104643bf4b3207912685610a561cb62017815b48bb3913be7)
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
    if(TEST native-kingdoms-campaign)
      set_tests_properties(native-kingdoms-campaign PROPERTIES TIMEOUT 180)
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
    file(WRITE "${oa_setup_path}-replay.txt" ${oa_setup_report}
      "Tick 100: state 0b808193, units 2, players 2, projectiles 0\n"
      "FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
      "FINAL slot 244 TARNECRO #59 XYZ 229252917,4063232,34868231 facing 59844 health 16000\n"
      "Ticks run: 100 of 100.\n")
    set(oa_move_order
      "MOVE slot 127 Move_Ground target XYZ 42991616,4063232,199229440\n")
    set(oa_move_start ${oa_move_order}
      "Tick 100: state 3aca4a62, units 2, players 2, projectiles 0\n")
    set(oa_move_end
      "FINAL slot 127 ARAKING #14 XYZ 42555000,4063232,199304480 facing 50906 health 16000\n"
      "FINAL slot 244 TARNECRO #59 XYZ 229252917,4063232,34868231 facing 59844 health 16000\n"
      "MOVE slot 127 final XYZ 42555000,4063232,199304480 arrived at tick 41\n")
    file(WRITE "${oa_setup_path}-move.txt" ${oa_setup_report}
      ${oa_move_start}
      ${oa_move_end}
      "Ticks run: 100 of 100.\n")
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
    file(WRITE "${oa_setup_path}-construction.txt" ${oa_setup_report} ${oa_construction_ticks}
      "FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
      "FINAL slot 244 TARNECRO #59 XYZ 230685727,4128768,33030145 facing 65516 health 16000\n"
      "Ticks run: 1700 of 1700.\n")
    file(WRITE "${oa_setup_path}-production.txt" ${oa_setup_report} ${oa_construction_ticks}
      "Tick 1800: state 27e7ded0, units 2, players 2, projectiles 0\n"
      "Tick 1900: state 8b76a70d, units 2, players 2, projectiles 0\n"
      "Tick 2000: state f58f9790, units 2, players 2, projectiles 0\n"
      "Tick 2100: state bb61200b, units 2, players 2, projectiles 0\n"
      "Tick 2200: state aae15c70, units 2, players 2, projectiles 0\n"
      "Tick 2300: state 261ff122, units 2, players 2, projectiles 0\n"
      "Tick 2400: state fdc154cb, units 2, players 2, projectiles 0\n"
      "Tick 2500: state db9c42d0, units 2, players 2, projectiles 0\n"
      "Tick 2600: state 1227b6ad, units 2, players 2, projectiles 0\n"
      "Tick 2700: state b289dc57, units 2, players 2, projectiles 0\n"
      "Tick 2800: state c7ebb55c, units 2, players 2, projectiles 0\n"
      "Tick 2900: state 3070489f, units 2, players 2, projectiles 0\n"
      "Tick 3000: state e4601492, units 2, players 2, projectiles 0\n"
      "FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
      "FINAL slot 244 TARNECRO #59 XYZ 230685727,4128768,33030145 facing 65516 health 16000\n"
      "Ticks run: 3000 of 3000.\n")
    function(oa_skirmish_replay_check mode ticks digest)
      set(path "${oa_setup_path}-${mode}")
      oa_add_kingdoms_native_check(native-kingdoms-skirmish-${mode} ${oa_kingdoms_start_check}
        --status 0 --stdout "${path}.txt" --home "${path}-home"
        --trace "${path}.oat" "${digest}" ${oa_kingdoms_window}
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
        --terrain "Abnar's Terrace" --match-ticks ${ticks} --seed 7 --trace-digest "${path}.oat" ${ARGN})
    endfunction()
    oa_skirmish_replay_check(replay 100 4bcf81d8b5ef356638fc18ad5b0fbafe74421a405bb589dd62115b18460c9421)
    set(oa_move_digest edb104cd4cecaeb626e8516aef018b4b56ed95cb3072ff4c10ee8f0be0188a33)
    oa_skirmish_replay_check(move 100 ${oa_move_digest} --give-orders)
    oa_skirmish_replay_check(construction 1700
      ef5332c015727a82cce62cbb3f98b54efed7c9a488be45555abb3f40f2f20f25)
    oa_skirmish_replay_check(production 3000
      32381eaf4553bb685a04540c4b874134a8c730bb28977d39dbe37bf0949140d4)
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-play ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py"
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-build ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" --build
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-controls ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" --controls
      $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute --seed 7)
    foreach(route IN ITEMS mind-control conversion)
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
    file(WRITE "${oa_setup_path}-ticks.txt" ${oa_setup_report}
      "Tick 100: state 0b808193, units 2, players 2, projectiles 0\n"
      "Tick 200: state c865d6e0, units 2, players 2, projectiles 0\n"
      "Model slot 127 at 576,465 layers 556,429..595,484 empty shadow projected\n"
      "FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
      "FINAL slot 244 TARNECRO #59 XYZ 230685727,4128768,33030145 facing 65516 health 16000\n"
      "Panel BottomBar at 0,911 size 512x49 state 1\n"
      "Panel UnitMenu at 1152,608 size 128x352 state 0\n"
      "Battle view: 1280x960 at 16,2544 pixels, visible units: 1.\n"
      "Mixed shroud cells: 58.\nTicks run: 200 of 200.\n")
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-ticks ${oa_kingdoms_start_check}
      --trace "${oa_setup_path}.oat" 16666e7ec9bf87da213efa07dd5892b0354c909f64b01cde3c80f200ac83fe3e
      --status 0 --stdout "${oa_setup_path}-ticks.txt" --home "${oa_setup_path}-ticks-home"
      ${oa_kingdoms_window} --picture "${oa_setup_path}.ppm" --size 1280x960
      --sha256 1ebbd18601730c0a0de45af9238c613fefae581ca077a02a3c7350513b214479
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
      --terrain "Abnar's Terrace" --match-ticks 200 --seed 7 --trace-digest "${oa_setup_path}.oat"
      --snapshot "${oa_setup_path}.ppm")

    # The native desktop consumes the unit animation roll once per scene.
    # Camera turns and ladder readbacks must preserve this same runtime stream.
    set(oa_frame_digest a8732e238f9b4208eef5422bb1f1a5d14dcffb78ff23e8ba5a4b37ac8e1138d7)
    set(oa_frame_loading ${oa_match_ground} "Play area: 512x432 pixels.\n" ${oa_match_terrain})
    set(oa_frame_setup ${oa_match_setup} ${oa_frame_loading} ${oa_match_commanders})
    set(oa_panel_positions
      "Panel BottomBar at 0,431 size 512x49 state 1\nPanel UnitMenu at 512,128 size 128x352 state ")
    set(oa_player_view
      "Battle view: 640x480 at 336,2824 pixels, visible units: 1.\n")
    set(oa_frame_panels "${oa_panel_positions}0\n" ${oa_player_view})
    set(oa_frame_ladder
      "Renderer: software (software)\n"
      "Renderer ladder: software, 0 differing pixels.\n"
      "Renderer ladder: hardware-2d, 0 differing pixels.\n"
      "Renderer ladder: legacy-3d, 0 differing pixels.\n"
      "Renderer ladder: full-3d, 0 differing pixels.\n")
    file(WRITE "${oa_setup_path}-frame-0.txt" ${oa_frame_setup}
      "Model slot 127 at 256,185 layers 236,149..275,218 empty shadow projected\n"
      ${oa_frame_panels} "Mixed shroud cells: 0.\n" ${oa_frame_ladder} "Ticks run: 0 of 0. No simulation digest.\n")
    file(WRITE "${oa_setup_path}-frame-100.txt" ${oa_frame_setup}
      ${oa_move_start}
      "Model slot 127 at 313,186 layers 290,141..357,208 empty shadow projected\n"
      ${oa_move_end}
      ${oa_frame_panels} "Mixed shroud cells: 65.\n" ${oa_frame_ladder} "Ticks run: 100 of 100.\n")
    function(oa_skirmish_frame_check map name ticks digest trace_digest report)
      set(path "${oa_setup_path}-frame-${name}")
      set(trace_check)
      set(order)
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
        --check-renderer-ladder --snapshot "${path}.ppm" ${order} ${ARGN})
    endfunction()
    oa_skirmish_frame_check("Abnar's Terrace" 0 0 e7dc0347f037ed42abdbcf307f17f3a51761598304f7fd854915c0b26b050a7a "" 0)
    set(oa_battle_digest 03e5a2e99865d5bec883a5a989ea65a4b432d431e0d3c5483ac2095bd9ba36a9)
    oa_skirmish_frame_check("Abnar's Terrace" 100 100 ${oa_battle_digest} ${oa_frame_digest} 100 --give-orders)
    file(WRITE "${oa_setup_path}-pointer.json"
      [=[{"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":563,"y":432}]}]}]=])
    oa_skirmish_frame_check("Abnar's Terrace" pointer 100
      e58d233cb0b2e64d0f8c9609a3df4d6eb1b06710bd7f89507edd36b58ee4a9a4
      ${oa_frame_digest} 100 --give-orders --input-events "${oa_setup_path}-pointer.json")

    # F2 while --play-demo is set draws the playback menu over the same battle.
    file(WRITE "${oa_setup_path}-playback.txt" "playback\n")
    file(WRITE "${oa_setup_path}-playback.json"
      [=[{"steps":[{"frame":1,"events":[{"kind":"key_down","key":"F2","scancode":59,"keycode":1073741883}]}]}]=])
    file(WRITE "${oa_setup_path}-playback-out.txt" ${oa_frame_setup}
      "Model slot 127 at 256,185 layers 236,149..275,218 empty shadow projected\n"
      ${oa_frame_panels} "Mixed shroud cells: 0.\n"
      "Ticks run: 0 of 0. No simulation digest.\n"
      "The recording is not played yet: this battle runs live.\n"
      "Playback menu oa_f2menu_replay\n"
      "OA screen oa_f2menu_replay\n")
    # The picture is the drawn menu: grey diplomacy, the crown, and the OA letters.
    oa_add_kingdoms_native_check(native-kingdoms-playback-menu ${oa_kingdoms_start_check}
      --status 0 --stdout "${oa_setup_path}-playback-out.txt"
      --home "${oa_setup_path}-playback-home" ${oa_kingdoms_window}
      --picture "${oa_setup_path}-playback.ppm" --size 640x480
      --sha256 1633678caa546a608c41b1eb0a5f5414048085a84695e061f9933e8c5af58aa6
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
      --terrain "Abnar's Terrace" --resolution 640x480 --match-ticks 0 --seed 7
      --snapshot "${oa_setup_path}-playback.ppm"
      --play-demo "${oa_setup_path}-playback.txt"
      --input-events "${oa_setup_path}-playback.json")

    # The same F2, then Resume, Stop watching, or the OA square.
    file(WRITE "${oa_setup_path}-playback-resume.json"
      [=[{"steps":[{"frame":1,"events":[{"kind":"key_down","key":"F2","scancode":59,"keycode":1073741883},{"kind":"button_down","x":454,"y":212,"button":"left"},{"kind":"button_up","x":454,"y":212,"button":"left"}]}]}]=])
    file(WRITE "${oa_setup_path}-playback-resume-out.txt" ${oa_frame_setup}
      "Model slot 127 at 256,185 layers 236,149..275,218 empty shadow projected\n"
      ${oa_frame_panels} "Mixed shroud cells: 0.\n"
      "Ticks run: 0 of 0. No simulation digest.\n"
      "The recording is not played yet: this battle runs live.\n"
      "Playback menu oa_f2menu_replay\n"
      "OA screen oa_f2menu_replay\n"
      "OA screen battlemenusingle\n")
    oa_add_kingdoms_native_check(native-kingdoms-playback-resume ${oa_kingdoms_start_check}
      --status 0 --stdout "${oa_setup_path}-playback-resume-out.txt"
      --home "${oa_setup_path}-playback-resume-home" ${oa_kingdoms_window}
      --picture "${oa_setup_path}-playback-resume.ppm" --size 640x480
      --sha256 e7dc0347f037ed42abdbcf307f17f3a51761598304f7fd854915c0b26b050a7a
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
      --terrain "Abnar's Terrace" --resolution 640x480 --match-ticks 0 --seed 7
      --snapshot "${oa_setup_path}-playback-resume.ppm"
      --play-demo "${oa_setup_path}-playback.txt"
      --input-events "${oa_setup_path}-playback-resume.json")
    file(WRITE "${oa_setup_path}-playback-stop.json"
      [=[{"steps":[{"frame":1,"events":[{"kind":"key_down","key":"F2","scancode":59,"keycode":1073741883},{"kind":"button_down","x":274,"y":139,"button":"left"},{"kind":"button_up","x":274,"y":139,"button":"left"}]}]}]=])
    file(WRITE "${oa_setup_path}-playback-stop-out.txt" ${oa_frame_setup}
      "Model slot 127 at 256,185 layers 236,149..275,218 empty shadow projected\n"
      ${oa_frame_panels} "Mixed shroud cells: 0.\n"
      "Ticks run: 0 of 0. No simulation digest.\n"
      "The recording is not played yet: this battle runs live.\n"
      "Playback menu oa_f2menu_replay\n"
      "OA screen oa_f2menu_replay\n"
      "Stop watching\n"
      "OA screen mainmenu1\n")
    oa_add_kingdoms_native_check(native-kingdoms-playback-stop ${oa_kingdoms_start_check}
      --status 0 --stdout "${oa_setup_path}-playback-stop-out.txt"
      --home "${oa_setup_path}-playback-stop-home" ${oa_kingdoms_window}
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
      --terrain "Abnar's Terrace" --resolution 640x480 --match-ticks 0 --seed 7
      --snapshot "${oa_setup_path}-playback-stop.ppm"
      --play-demo "${oa_setup_path}-playback.txt"
      --input-events "${oa_setup_path}-playback-stop.json")
    file(WRITE "${oa_setup_path}-playback-oa.json"
      [=[{"steps":[{"frame":1,"events":[{"kind":"key_down","key":"F2","scancode":59,"keycode":1073741883},{"kind":"button_down","x":416,"y":226,"button":"left"},{"kind":"button_up","x":416,"y":226,"button":"left"}]}]}]=])
    file(WRITE "${oa_setup_path}-playback-oa-out.txt" ${oa_frame_setup}
      "Model slot 127 at 256,185 layers 236,149..275,218 empty shadow projected\n"
      ${oa_frame_panels} "Mixed shroud cells: 0.\n"
      "Ticks run: 0 of 0. No simulation digest.\n"
      "The recording is not played yet: this battle runs live.\n"
      "Playback menu oa_f2menu_replay\n"
      "OA screen oa_f2menu_replay\n"
      "OA screen oa_settings\n")
    oa_add_kingdoms_native_check(native-kingdoms-playback-oa ${oa_kingdoms_start_check}
      --status 0 --stdout "${oa_setup_path}-playback-oa-out.txt"
      --home "${oa_setup_path}-playback-oa-home" ${oa_kingdoms_window}
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
      --terrain "Abnar's Terrace" --resolution 640x480 --match-ticks 0 --seed 7
      --snapshot "${oa_setup_path}-playback-oa.ppm"
      --play-demo "${oa_setup_path}-playback.txt"
      --input-events "${oa_setup_path}-playback-oa.json")

    # The commander is still walking here. It reaches its destination at tick 37.
    file(WRITE "${oa_setup_path}-frame-walking.txt" ${oa_frame_setup} ${oa_move_order}
      "Model slot 127 at 283,191 layers 260,146..323,213 empty shadow projected\n"
      "FINAL slot 127 ARAKING #14 XYZ 40595387,4063232,199636747 facing 50904 health 16000\n"
      "FINAL slot 244 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000\n"
      "MOVE slot 127 final XYZ 40595387,4063232,199636747 has not reached the goal\n"
      ${oa_frame_panels} "Mixed shroud cells: 63.\n" ${oa_frame_ladder} "Ticks run: 21 of 21.\n")
    oa_skirmish_frame_check("Abnar's Terrace" walking 21
      18036523cd46aa007b2b2d34bf286748cdda2cb3b9a862a548d4825c5ae19660
      cc1310f951275942df1ce93c9cbd81eb875a84a91a1c53a6ae7b1cc25c506864
      walking --give-orders --input-events "${oa_setup_path}-pointer.json")

    # Compare the player's view and the builder's view of the same tick.
    file(WRITE "${oa_setup_path}-castle.json" [=[{"view_unit":285,"steps":[]}]=])
    set(oa_castle_trace 986c633cddb7af1e8eb84e669c3074cdef3c08347d649cc76a5a8c384625299c)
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
    file(WRITE "${oa_setup_path}-frame-stationary.txt" ${oa_frame_setup} ${oa_castle_start}
      ${oa_player_units} ${oa_frame_panels} ${oa_player_end})
    oa_skirmish_frame_check("Abnar's Terrace" stationary 594
      92754632b7b33941ed22197b13c4cfd0409870bd8e51768ef639bdd26739df59
      ${oa_castle_trace}
      stationary --input-events "${oa_setup_path}-pointer.json")
    file(WRITE "${oa_setup_path}-selected.json" [=[{"show_damage":true,"select_visible":true,"steps":[]}]=])
    set(oa_selected_panels "${oa_panel_positions}1\n"
      "Build menu: ARAWALL ARANGATE ARALODE ARAAT ARATRANS ARAKEEP ARAGOD\n" ${oa_player_view})
    file(WRITE "${oa_setup_path}-frame-selected.txt" ${oa_frame_setup} ${oa_castle_start}
      "Selected local units: 1.\n" ${oa_player_units} ${oa_selected_panels} ${oa_player_end})
    oa_skirmish_frame_check("Abnar's Terrace" selected 594
      9a018db3a17a337e06ebd4e4eca756dc277ca86bee388bbb73e9c0255d36bbae
      ${oa_castle_trace} selected --input-events "${oa_setup_path}-selected.json")
    file(WRITE "${oa_setup_path}-frame-construction.txt" ${oa_frame_setup} ${oa_castle_start}
      "Viewing seat 1, slot 285, build remaining 0.709627.\n"
      "Model slot 285 at 256,216 layers 168,121..339,388 empty shadow projected\n"
      "Model slot 244 at 343,392 layers 313,327..379,421 empty shadow projected\n"
      "FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
      "FINAL slot 244 TARNECRO #59 XYZ 230685727,4128768,33030145 facing 65516 health 16000\n"
      "Panel BottomBar at 0,431 size 512x49 state 1\n"
      "Panel UnitMenu at 512,128 size 128x352 state 0\n"
      "Battle view: 640x480 at 2928,185 pixels, visible units: 2.\n"
      "Mixed shroud cells: 33.\n"
      ${oa_frame_ladder} "Ticks run: 594 of 594.\n")
    oa_skirmish_frame_check("Abnar's Terrace" construction 594
      ${oa_castle_digest}
      ${oa_castle_trace}
      construction --input-events "${oa_setup_path}-castle.json")

    # Isolate the selection ring and builder panel from health plates.
    file(WRITE "${oa_setup_path}-builder.json" [=[{"select_visible":true,"steps":[]}]=])
    oa_skirmish_frame_check("Abnar's Terrace" builder 594
      c74d15bda966839d366fd185756a610c3221e16b5dce3ae310e830f9d16bd441
      ${oa_castle_trace} selected --input-events "${oa_setup_path}-builder.json")
    file(WRITE "${oa_setup_path}-health.json" [=[{"view_unit":285,"show_damage":true,"steps":[]}]=])
    oa_skirmish_frame_check("Abnar's Terrace" health 594
      3d2f67137102f5b6bb81ba8bd88c8cc471e953b78e8c13117e45f67c752bba5b
      ${oa_castle_trace} construction --input-events "${oa_setup_path}-health.json")

    set(oa_complete_ticks ${oa_castle_start}
      "Tick 600: state b15d0a7a, units 3, players 2, projectiles 0\n"
      "Tick 700: state 4379d2ce, units 3, players 2, projectiles 0\n"
      "Tick 800: state b3d8639f, units 3, players 2, projectiles 0\n"
      "Tick 900: state 5cf4f43a, units 3, players 2, projectiles 0\n"
      "Tick 1000: state 83ed0d2b, units 3, players 2, projectiles 0\n"
      "Tick 1100: state 7e893be8, units 3, players 2, projectiles 0\n"
      "Tick 1200: state 9360f60b, units 3, players 2, projectiles 0\n"
      "Tick 1300: state 2716fb11, units 3, players 2, projectiles 0\n"
      "Tick 1400: state a0f7397f, units 3, players 2, projectiles 0\n"
      "Tick 1500: state a0f1de47, units 3, players 2, projectiles 0\n"
      "Tick 1600: state f1b2de9d, units 3, players 2, projectiles 0\n")
    file(WRITE "${oa_setup_path}-frame-complete.txt" ${oa_frame_setup} ${oa_complete_ticks}
      "Viewing seat 1, slot 285, build remaining 0.\n"
      "Model slot 285 at 256,216 layers 168,121..339,388 empty shadow projected\n"
      "Model slot 244 at 343,392 layers 313,330..372,421 empty shadow projected\n"
      "FINAL slot 127 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
      "FINAL slot 244 TARNECRO #59 XYZ 214419089,4063232,39853534 facing 4823 health 16000\n"
      "FINAL slot 285 TARCASTL #40 XYZ 208666624,4063232,28311552 facing 30766 health 16558\n"
      "Panel BottomBar at 0,431 size 512x49 state 1\n"
      "Panel UnitMenu at 512,128 size 128x352 state 0\n"
      "Battle view: 640x480 at 2928,185 pixels, visible units: 2.\n"
      "Mixed shroud cells: 38.\n"
      ${oa_frame_ladder} "Ticks run: 1684 of 1684.\n")
    oa_skirmish_frame_check("Abnar's Terrace" complete 1684
      a17805e90a0abf077d0bf441a13b3d7ecd75f3ec5999c7f90795af3a9bea6a3e
      3b3581265a787c40a4ef07867f401bcee6656ad9de7926490cbf4b4569171298
      complete --input-events "${oa_setup_path}-castle.json")

    # The fixed-start replay follows the factory's first completed TARTROOP.
    file(WRITE "${oa_setup_path}-product.json"
      [=[{"steps":[],"view_unit":166,"random_start_locations":false}]=])
    file(WRITE "${oa_setup_path}-frame-product.txt" ${oa_match_roster}
      "Setup SHA-256: 22498e86fdf3800132719a497ddb4b8feb5d3b7aee1ca580794e93f6e8ec02dc\n" ${oa_frame_loading}
      "LIVE slot 54 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
      "LIVE slot 277 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000\n"
      "Requested match seed: 7\n"
      "Tick 100: state 4d9617cc, units 2, players 2, projectiles 0\n"
      "Tick 200: state 23602282, units 3, players 2, projectiles 0\n"
      "Tick 300: state 54c6d4ca, units 3, players 2, projectiles 0\n"
      "Tick 400: state 8ca26f4e, units 3, players 2, projectiles 0\n"
      "Tick 500: state 509f520b, units 3, players 2, projectiles 0\n"
      "Tick 600: state 852b31c7, units 3, players 2, projectiles 0\n"
      "Tick 700: state f60ef05d, units 3, players 2, projectiles 0\n"
      "Tick 800: state 9f52c959, units 3, players 2, projectiles 0\n"
      "Tick 900: state 06968fc7, units 3, players 2, projectiles 0\n"
      "Tick 1000: state 8d77a901, units 3, players 2, projectiles 0\n"
      "Tick 1100: state e996cafa, units 3, players 2, projectiles 0\n"
      "Tick 1200: state 6265517b, units 3, players 2, projectiles 0\n"
      "Tick 1300: state db4c6a7d, units 3, players 2, projectiles 0\n"
      "Tick 1400: state 851b1f08, units 3, players 2, projectiles 0\n"
      "Tick 1500: state 4219a87a, units 3, players 2, projectiles 0\n"
      "Tick 1600: state 15649beb, units 3, players 2, projectiles 0\n"
      "Tick 1700: state 0121c639, units 3, players 2, projectiles 0\n"
      "Tick 1800: state 698428b3, units 5, players 2, projectiles 0\n"
      "Tick 1900: state 18c19b96, units 5, players 2, projectiles 0\n"
      "Tick 2000: state c260ab27, units 5, players 2, projectiles 0\n"
      "Factory slot 235 completed slot 166.\n"
      "Viewing seat 1, slot 166, build remaining 0.\n"
      "Model slot 235 at 257,22 layers 169,-73..350,130 208,7..304,194 shadow projected\n"
      "Model slot 166 at 256,216 layers 235,183..276,236 empty shadow animated\n"
      "Model slot 277 at -7,232 layers -42,193..19,254 empty shadow projected\n"
      "FINAL slot 54 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
      "FINAL slot 166 TARTROOP #67 XYZ 208634881,4063232,41091058 facing 32752 health 2611\n"
      "FINAL slot 235 TARCASTL #40 XYZ 208666624,4063232,28311552 facing 35749 health 16558\n"
      "FINAL slot 277 TARNECRO #59 XYZ 191365121,4128768,42078241 facing 16352 health 16000\n"
      "${oa_panel_positions}0\n"
      "Battle view: 640x480 at 2927,379 pixels, visible units: 3.\n"
      "Mixed shroud cells: 41.\n"
      ${oa_frame_ladder} "Ticks run: 2094 of 2094.\n")
    oa_skirmish_frame_check("Abnar's Terrace" product 2094
      37411c6400a993dbb76600f77aaa01032e248214f5bcfe63b416a11c479d5641
      72f2000d318eb8c7f75e0bd34514408090342d778b70a7e373f613b1dd999b75
      product --input-events "${oa_setup_path}-product.json")

    file(WRITE "${oa_setup_path}-drag.json"
      [=[{"steps":[{"frame":1,"events":[{"kind":"button_down","x":202,"y":119,"button":"left"},{"kind":"pointer_move","x":308,"y":236}]}]}]=])
    oa_skirmish_frame_check("Abnar's Terrace" drag 594
      cf7ba5763d8891af8f24155606643c11a8138c9eae1d651840448329153b7a5f
      ${oa_castle_trace} stationary --input-events "${oa_setup_path}-drag.json")

    # Inner Circle uses fixed starts for the combat and construction routes.
    # A turn away from the opposing monarch leaves a clear view of the
    # projectile before it strikes. Both pictures use the same orders.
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
    foreach(outcome IN ITEMS attack defeat victory)
      oa_add_kingdoms_native_check(native-kingdoms-skirmish-${outcome} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" --${outcome} "${oa_setup_path}-flight.json"
        $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
    endforeach()
    set(oa_approach ${oa_circle_start}
      "Order after tick 1: MOVE slot 54 Move_Ground target XYZ 161480704,4194304,171966464\n"
      "Tick 100: state 28c5c9a9, units 2, players 2, projectiles 0\n"
      "Tick 200: state 65616faa, units 2, players 2, projectiles 0\n"
      "Tick 300: state 7e9bb226, units 2, players 2, projectiles 0\n"
      "Tick 400: state 96cd13bc, units 3, players 2, projectiles 0\n"
      "Tick 500: state 950297d1, units 3, players 2, projectiles 0\n"
      "Tick 600: state 5c243345, units 3, players 2, projectiles 0\n"
      "Tick 700: state fa7e0e95, units 3, players 2, projectiles 0\n"
      "Tick 800: state a366ec22, units 3, players 2, projectiles 0\n"
      "Tick 900: state 31f89b5b, units 4, players 2, projectiles 0\n"
      "Tick 1000: state c0f80b68, units 4, players 2, projectiles 0\n"
      "Tick 1100: state c2f262f8, units 4, players 2, projectiles 0\n"
      "Tick 1200: state e8824026, units 4, players 2, projectiles 0\n"
      "Order after tick 1280: MOVE slot 54 Move_Ground target XYZ 161480704,4128768,141557760\n"
      "Tick 1300: state 27e9006f, units 4, players 2, projectiles 0\n"
      "Tick 1400: state f7bb4a9f, units 4, players 2, projectiles 0\n"
      "Tick 1500: state d11d36b4, units 4, players 2, projectiles 0\n"
      "Tick 1600: state e9fa5c8e, units 4, players 2, projectiles 0\n"
      "Order after tick 1610: MOVE slot 54 Move_Ground target XYZ 169869312,4128768,137363456\n"
      "Tick 1700: state 07f22a9c, units 4, players 2, projectiles 0\n"
      "Order after tick 1770: MOVE slot 54 Move_Ground target XYZ 169869312,4128768,37748736\n"
      "Tick 1800: state 2d61ff3e, units 4, players 2, projectiles 0\n"
      "Tick 1900: state 8718b416, units 4, players 2, projectiles 0\n"
      "Tick 2000: state d9340e32, units 4, players 2, projectiles 0\n"
      "Tick 2100: state c57f07b6, units 4, players 2, projectiles 0\n"
      "Tick 2200: state 699d0ef6, units 4, players 2, projectiles 0\n"
      "Tick 2300: state bcaa7954, units 4, players 2, projectiles 0\n"
      "Tick 2400: state c667b633, units 4, players 2, projectiles 0\n"
      "Tick 2500: state c979609c, units 5, players 2, projectiles 0\n"
      "Tick 2600: state ed330fd2, units 5, players 2, projectiles 1\n"
      "Tick 2700: state 1eab2050, units 4, players 2, projectiles 0\n"
      "Tick 2800: state 5b4070a5, units 4, players 2, projectiles 1\n")
    set(oa_flight_start ${oa_approach}
      "Order after tick 2810: MOVE slot 54 Move_Ground target XYZ 139460608,4128768,37748736\n"
      "Tick 2900: state 2cc1dfc6, units 4, players 2, projectiles 0\n"
      "Tick 3000: state a3fa2668, units 4, players 2, projectiles 0\n"
      "Order after tick 3050: MOVE slot 54 Move_Ground target XYZ 167772160,4128768,40894464\n"
      "Tick 3100: state d835541c, units 4, players 2, projectiles 0\n"
      "Viewing seat 0, slot 54, build remaining 0.\n")
    file(WRITE "${oa_setup_path}-frame-flight.txt" ${oa_flight_start}
      "Model slot 277 at 271,55 layers 248,23..293,77 empty shadow projected\n"
      "Model slot 259 at 296,112 layers 223,19..368,206 248,109..343,284 shadow projected\n"
      "Model slot 54 at 256,216 layers 234,138..277,237 empty shadow projected\n"
      "FINAL slot 54 ARAKING #14 XYZ 169345025,4063232,51904513 facing 1480 health 15532\n"
      "FINAL slot 178 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680\n"
      "FINAL slot 259 TARCASTL #40 XYZ 171966464,4063232,45088768 facing 32976 health 15382\n"
      "FINAL slot 277 TARNECRO #59 XYZ 170344029,4128768,41418751 facing 32860 health 16000\n"
      "MOVE slot 54 final XYZ 169345025,4063232,51904513 has not reached the goal\n"
      "${oa_panel_positions}0\n"
      "Battle view: 640x480 at 2328,545 pixels, visible units: 3.\n"
      "Mixed shroud cells: 65.\n"
      ${oa_frame_ladder} "Ticks run: 3105 of 3105.\n")
    oa_skirmish_frame_check("Inner Circle" flight 3105
      3a897972abb2c7095001ca254ef328f63d020948ace045d7a2a2dcd8010e4f11
      880baab660e6a8c17549d5c1fd5bd18f4fd3fbc956106b9cec4b76178d35a538
      flight --input-events "${oa_setup_path}-flight.json")

    file(WRITE "${oa_setup_path}-frame-hit.txt" ${oa_flight_start}
      "Model slot 277 at 271,55 layers 248,23..293,77 empty shadow projected\n"
      "Model slot 259 at 296,112 layers 223,19..368,206 248,109..343,284 shadow projected\n"
      "Model slot 54 at 256,216 layers 234,138..277,237 empty shadow projected\n"
      "FINAL slot 54 ARAKING #14 XYZ 169345025,4063232,51904513 facing 1480 health 15532\n"
      "FINAL slot 178 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680\n"
      "FINAL slot 259 TARCASTL #40 XYZ 171966464,4063232,45088768 facing 32976 health 15382\n"
      "FINAL slot 277 TARNECRO #59 XYZ 170344029,4128768,41418751 facing 32860 health 16000\n"
      "MOVE slot 54 final XYZ 169345025,4063232,51904513 has not reached the goal\n"
      "${oa_panel_positions}0\n"
      "Battle view: 640x480 at 2328,545 pixels, visible units: 3.\n"
      "Mixed shroud cells: 65.\n"
      ${oa_frame_ladder} "Ticks run: 3110 of 3110.\n")
    oa_skirmish_frame_check("Inner Circle" hit 3110
      b0ade0ddbfe22fa5749c99b5d91c737761c266a544116a4d664b7ceb629ada89
      2717de56dbbd48ee160a41c61f4756221586f5995392eb6afae0493c51b29203
      hit --input-events "${oa_setup_path}-flight.json")

    file(WRITE "${oa_setup_path}-wall.json" [=[{"random_start_locations":false,"steps": [], "moves": [{"tick": 1, "x": 34, "z": 164, "slot": 54, "build": "ARAWALL"}], "view_unit": 54}]=])
    file(WRITE "${oa_setup_path}-frame-wall.txt" ${oa_circle_start}
      "Order after tick 1: BUILD ARAWALL slot 54 MobileBuild target XYZ 35651584,4128768,171966464\n"
      "Tick 100: state a6002dcb, units 3, players 2, projectiles 0\n"
      "Tick 200: state 7ab77433, units 3, players 2, projectiles 0\n"
      "Viewing seat 0, slot 54, build remaining 0.\n"
      "Feature model 4 at 295,216 layers 276,168..313,234 empty shadow projected\n"
      "Model slot 54 at 256,217 layers 231,170..279,237 empty shadow projected\n"
      "FINAL slot 54 ARAKING #14 XYZ 33117816,4128768,172041504 facing 49461 health 16000\n"
      "FINAL slot 277 TARNECRO #59 XYZ 145507340,4128768,36716202 facing 16352 health 16000\n"
      "${oa_panel_positions}0\n"
      "Battle view: 640x480 at 249,2377 pixels, visible units: 1.\n"
      "Mixed shroud cells: 60.\n"
      ${oa_frame_ladder} "Ticks run: 240 of 240.\n")
    oa_skirmish_frame_check("Inner Circle" wall 240
      204ed78117a2f94e50078db124678aea3dd898d083ae98c30fae3440b997b0b3
      0224bfb7b9a341a2516986cac75e21dfa69b37ba817be4ff605197232e726769
      wall --input-events "${oa_setup_path}-wall.json")

    file(WRITE "${oa_setup_path}-tower.json" [=[{"random_start_locations":false,"steps": [], "moves": [{"tick": 1, "x": 34, "z": 164, "slot": 54, "build": "ARAAT"}], "view_unit": 54}]=])
    file(WRITE "${oa_setup_path}-frame-tower.txt" ${oa_circle_start}
      "Order after tick 1: BUILD ARAAT slot 54 MobileBuild target XYZ 35651584,4128768,171966464\n"
      "Tick 100: state 1df4dc8b, units 3, players 2, projectiles 0\n"
      "Tick 200: state 0b515774, units 3, players 2, projectiles 0\n"
      "Tick 300: state 81a99bcf, units 3, players 2, projectiles 0\n"
      "Tick 400: state 1e79749c, units 4, players 2, projectiles 0\n"
      "Tick 500: state 04f85b63, units 4, players 2, projectiles 0\n"
      "Tick 600: state c1620d73, units 4, players 2, projectiles 0\n"
      "Tick 700: state 7d8e8c2e, units 4, players 2, projectiles 0\n"
      "Tick 800: state 2f7309eb, units 4, players 2, projectiles 0\n"
      "Tick 900: state a97bb2b3, units 4, players 2, projectiles 0\n"
      "Viewing seat 0, slot 54, build remaining 0.\n"
      "Model slot 54 at 256,217 layers 227,172..278,238 empty shadow projected\n"
      "Model slot 81 at 303,224 layers 277,155..329,250 empty shadow projected\n"
      "FINAL slot 54 ARAKING #14 XYZ 33117816,4128768,172041504 facing 47631 health 16000\n"
      "FINAL slot 81 ARAAT #2 XYZ 36175872,4128768,172490752 facing 32768 health 4464\n"
      "FINAL slot 210 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680\n"
      "FINAL slot 277 TARNECRO #59 XYZ 168495867,4128768,36722873 facing 49251 health 16000\n"
      "${oa_panel_positions}0\n"
      "Battle view: 640x480 at 249,2377 pixels, visible units: 2.\n"
      "Mixed shroud cells: 60.\n"
      ${oa_frame_ladder} "Ticks run: 900 of 900.\n")
    oa_skirmish_frame_check("Inner Circle" tower 900
      b5a2a9a920d3053e71cb8337d52f740333af8efafc1d0a11e0c0b9b1f999e648
      76d064805a2bb074d4bbc880b5bc620f3d8e371618b9fe242657067fa38772fb
      tower --input-events "${oa_setup_path}-tower.json")

    file(WRITE "${oa_setup_path}-destruct.json" [=[{"random_start_locations":false,"steps":[],"moves":[{"tick":1,"slot":54,"x":34,"z":164,"build":"ARAAT"},{"tick":1200,"slot":98,"self_destruct":true}],"view_unit":54}]=])
    file(WRITE "${oa_setup_path}-frame-destruct.txt" ${oa_circle_start}
      "Order after tick 1: BUILD ARAAT slot 54 MobileBuild target XYZ 35651584,4128768,171966464\n"
      "Tick 100: state 1df4dc8b, units 3, players 2, projectiles 0\n"
      "Tick 200: state 0b515774, units 3, players 2, projectiles 0\n"
      "Tick 300: state 81a99bcf, units 3, players 2, projectiles 0\n"
      "Tick 400: state 1e79749c, units 4, players 2, projectiles 0\n"
      "Tick 500: state 04f85b63, units 4, players 2, projectiles 0\n"
      "Tick 600: state c1620d73, units 4, players 2, projectiles 0\n"
      "Tick 700: state 7d8e8c2e, units 4, players 2, projectiles 0\n"
      "Tick 800: state 2f7309eb, units 4, players 2, projectiles 0\n"
      "Tick 900: state a97bb2b3, units 4, players 2, projectiles 0\n"
      "Tick 1000: state c0bb39a0, units 4, players 2, projectiles 0\n"
      "Tick 1100: state d2b82b23, units 4, players 2, projectiles 0\n"
      "Tick 1200: state fe73d738, units 4, players 2, projectiles 0\n"
      "Order after tick 1200: SelfDestruct slot 98\n"
      "Tick 1300: state 8c8edffe, units 4, players 2, projectiles 0\n"
      "Tick 1400: state 388c661b, units 3, players 2, projectiles 0\n"
      "Viewing seat 0, slot 54, build remaining 0.\n"
      "Model slot 54 at 256,217 layers 234,172..295,238 empty shadow projected\n"
      "FINAL slot 54 ARAKING #14 XYZ 33117816,4128768,172041504 facing 47631 health 16000\n"
      "FINAL slot 210 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680\n"
      "FINAL slot 285 TARCASTL #40 XYZ 152043520,4128768,28311552 facing 34901 health 14466\n"
      "${oa_panel_positions}0\n"
      "Battle view: 640x480 at 249,2377 pixels, visible units: 1.\n"
      "Mixed shroud cells: 74.\n"
      ${oa_frame_ladder} "Ticks run: 1470 of 1470.\n")
    oa_skirmish_frame_check("Inner Circle" destruct 1470
      892a60f6ce9522191bc395baf8b65d6085205e7812b1f35aae30467f2327ae2d
      092a6885d01d47fe973004fd1fe06aec5a357eeaeb7803e45e8d17cb38b86c1c
      destruct --input-events "${oa_setup_path}-destruct.json")

    # The opposing monarch attacks the gate. In the later view the builder
    # has withdrawn and the wreck occupies the gate's original site.
    set(oa_gate_attack ${oa_approach}
      "Order after tick 2810: MOVE slot 54 Move_Ground target XYZ 158334976,4128768,37748736\n"
      "Tick 2900: state 218f0689, units 4, players 2, projectiles 0\n"
      "Order after tick 2960: BUILD ARANGATE slot 54 MobileBuild target XYZ 147849216,4128768,37748736\n"
      "Tick 3000: state 0f212c36, units 4, players 2, projectiles 0\n"
      "Tick 3100: state ea3d5d26, units 4, players 2, projectiles 0\n"
      "Tick 3200: state dd35f19b, units 4, players 2, projectiles 0\n"
      "Tick 3300: state 69aa8e7a, units 4, players 2, projectiles 0\n"
      "Tick 3400: state 7f5c4b2b, units 4, players 2, projectiles 0\n"
      "Tick 3500: state fccd3496, units 4, players 2, projectiles 0\n"
      "Tick 3600: state b8cc6a41, units 4, players 2, projectiles 0\n"
      "Tick 3700: state e8f6a825, units 4, players 2, projectiles 0\n"
      "Tick 3800: state b8ae4e2c, units 4, players 2, projectiles 0\n"
      "Tick 3900: state a71461f4, units 4, players 2, projectiles 0\n"
      "Tick 4000: state 05385799, units 4, players 2, projectiles 0\n"
      "Tick 4100: state af8aac8c, units 4, players 2, projectiles 0\n"
      "Tick 4200: state 37f2e0c7, units 4, players 2, projectiles 0\n"
      "Tick 4300: state 088e3323, units 4, players 2, projectiles 0\n"
      "Tick 4400: state e1a95541, units 4, players 2, projectiles 0\n"
      "Tick 4500: state 6e6291da, units 4, players 2, projectiles 0\n"
      "Tick 4600: state ecbf0cd7, units 4, players 2, projectiles 0\n"
      "Tick 4700: state 0c0886bb, units 4, players 2, projectiles 0\n")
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
    set(oa_gate_units
      "FINAL slot 54 ARAKING #14 XYZ 169345025,4063232,51904513 facing 9097 health 16000\n"
      "FINAL slot 178 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680\n"
      "FINAL slot 259 TARCASTL #40 XYZ 171966464,4063232,45088768 facing 32976 health 16558\n"
      "FINAL slot 277 TARNECRO #59 XYZ 170344029,4128768,41418751 facing 32860 health 16000\n"
      "${oa_panel_positions}0\n")
    set(oa_gate_trace ca071f32e27ebe2d38d1929ec6c208948c3a01e42e0a835a8ba70e28b1abed40)
    file(WRITE "${oa_setup_path}-frame-fire.txt" ${oa_gate_attack}
      "Viewing seat 0, slot 54, build remaining 0.\n"
      "Model slot 277 at 271,55 layers 248,23..293,77 empty shadow projected\n"
      "Model slot 259 at 296,112 layers 223,19..368,206 248,109..343,284 shadow projected\n"
      "Model slot 54 at 256,216 layers 228,148..282,242 empty shadow projected\n"
      ${oa_gate_units}
      "Battle view: 640x480 at 2328,545 pixels, visible units: 3.\n"
      "Mixed shroud cells: 65.\n"
      ${oa_frame_ladder} "Ticks run: 4750 of 4750.\n")
    oa_skirmish_frame_check("Inner Circle" fire 4750
      e73d97297f346012810aa4a31881afecabb3062f5ca4e52405cfba2624820876
      ${oa_gate_trace}
      fire --input-events "${oa_setup_path}-fire.json")

    # Follow the gate as well as its builder. Both towers stay in view on a turn.
    file(READ "${oa_setup_path}-fire.json" gate_orders)
    string(JSON gate_orders SET "${gate_orders}" view_unit 75)
    file(WRITE "${oa_setup_path}-gate.json" "${gate_orders}")
    file(WRITE "${oa_setup_path}-frame-gate.txt" ${oa_gate_attack}
      "Viewing seat 0, slot 75, build remaining 0.\n"
      "Model slot 54 at 391,216 layers 348,166..410,235 empty shadow projected\n"
      "Model slot 75 at 256,217 layers 142,138..369,251 115,116..365,150 shadow projected\n"
      "Model slot 166 at 48,233 layers 5,186..90,276 14,120..81,262 shadow projected\n"
      "Model slot 277 at 127,234 layers 100,192..161,260 empty shadow projected\n"
      ${oa_gate_units}
      "Battle view: 640x480 at 2000,328 pixels, visible units: 4.\n"
      "Mixed shroud cells: 23.\n"
      ${oa_frame_ladder} "Ticks run: 4750 of 4750.\n")
    oa_skirmish_frame_check("Inner Circle" gate 4750
      0cea19b1cc863b1b8cbf92f4792001b746fed2043000d95933e0d83a07d107bd
      ${oa_gate_trace} gate --input-events "${oa_setup_path}-gate.json")

    file(WRITE "${oa_setup_path}-wreck.json" [=[
{"random_start_locations":false,"steps": [], "view_unit": 277, "moves": [
    {"tick": 1, "slot": 54, "x": 154, "z": 164},
    {"tick": 1280, "slot": 54, "x": 154, "z": 135},
    {"tick": 1610, "slot": 54, "x": 162, "z": 131},
    {"tick": 1770, "slot": 54, "x": 162, "z": 36},
    {"tick": 2810, "slot": 54, "x": 151, "z": 36},
    {"tick": 2960, "x": 141, "z": 36, "slot": 54, "build": "ARANGATE"},
    {"tick": 5100, "slot": 54, "x": 160, "z": 36}
]}
]=])
    file(WRITE "${oa_setup_path}-frame-wreck.txt" ${oa_gate_attack}
      "Tick 4800: state f4b1f4c0, units 4, players 2, projectiles 0\n"
      "Tick 4900: state 13e6bccd, units 4, players 2, projectiles 0\n"
      "Tick 5000: state 9c38d49a, units 4, players 2, projectiles 0\n"
      "Tick 5100: state ff814f58, units 4, players 2, projectiles 0\n"
      "Order after tick 5100: MOVE slot 54 Move_Ground target XYZ 167772160,4128768,37748736\n"
      "Tick 5200: state 456c030c, units 4, players 2, projectiles 0\n"
      "Tick 5300: state 5d4dc1ef, units 4, players 2, projectiles 0\n"
      "Viewing seat 1, slot 277, build remaining 0.\n"
      "Model slot 277 at 256,216 layers 233,184..278,238 empty shadow projected\n"
      "Model slot 259 at 281,273 layers 208,180..353,367 233,270..328,445 shadow projected\n"
      "Model slot 54 at 241,377 layers 219,301..262,398 empty shadow projected\n"
      "FINAL slot 54 ARAKING #14 XYZ 169345025,4063232,51904513 facing 1155 health 16000\n"
      "FINAL slot 178 tarlode #54 XYZ 134217728,4128768,38797312 facing 32768 health 5680\n"
      "FINAL slot 259 TARCASTL #40 XYZ 171966464,4063232,45088768 facing 32976 health 16558\n"
      "FINAL slot 277 TARNECRO #59 XYZ 170344029,4128768,41418751 facing 32860 health 16000\n"
      "MOVE slot 54 final XYZ 169345025,4063232,51904513 has not reached the goal\n"
      "${oa_panel_positions}0\n"
      "Battle view: 640x480 at 2343,384 pixels, visible units: 3.\n"
      "Mixed shroud cells: 44.\n"
      ${oa_frame_ladder} "Ticks run: 5300 of 5300.\n")
    oa_skirmish_frame_check("Inner Circle" wreck 5300
      287b94192c0fd46eb94b0938c5e289153690be4e062e871c75fd2e096d201b3b
      dd17fbc27ec1d2652c0011885bb0d5e901ae3255e5eda31b8305bb2694db03ec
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
    function(oa_kingdoms_battle_renderer scene pictures triangles map report ticks trace pin)
      set(battle_outputs "")
      set(battle "${oa_setup_path}-${scene}-${mode}")
      file(READ "${oa_setup_path}-frame-${report}.txt" desktop)
      string(CONCAT ladder ${oa_frame_ladder})
      set(battle_digest --sha256 ${pin})
      set(objects "")
      if(turn)
        set(battle_digest "")
        set(objects "Standing pictures: ${pictures}.\nPosed triangles: ${triangles}.\n")
      endif()
      # The castle projects one pixel to the left on the turn. The entire
      # plate must remain level and identical to the classic health texture.
      if(scene STREQUAL "health")
        set(plate_x 240)
        if(turn)
          set(plate_x 239)
        endif()
        list(APPEND battle_digest --region ${plate_x} 224 32 5
          4ba55205bca2d24bf34ee8441c89dee028f59e8d31bcb0d9589a0ca0e8b0132f)
      elseif(scene STREQUAL "drag")
        # Both strokes across the top of the pointer rectangle, including its corners.
        list(APPEND battle_digest --region 202 119 107 2
          d5efbdf2a3493fc560eadfee62df465cd483ab8ec8e45cac4739fc85b9aa9268)
      endif()
      foreach(backend IN LISTS backends)
        list(LENGTH battle_outputs index)
        set(result "Renderer: ${renderer} (${backend})\n${objects}${turn}Renderer ladder: ${renderer}, 0 differing pixels.\n")
        string(REPLACE "${ladder}" "${result}" selected "${desktop}")
        file(WRITE "${battle}-${index}.txt" "${selected}")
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

    # At the classic angle and native scale every display pixel must match
    # the software picture. Each case also checks the path used to draw it.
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
        set(turn "Turned terrain: stable at the same focus.\n")
      endif()
      set(outputs "")
      foreach(backend IN LISTS ARGN)
        list(LENGTH outputs index)
        set(expected "${path}-${index}.txt")
        file(WRITE "${expected}" "Total Annihilation: Kingdoms\nArchives mounted: 16\n"
          "Terrain: Abnar's Terrace, 288x224 cells\nStartPos1: 37,190 cells\n"
          "Renderer: ${renderer} (${backend})\n${turn}Renderer ladder: ${renderer}, 0 differing pixels.\n"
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
      oa_kingdoms_battle_renderer(battle 2 241 ${oa_replay_100})
      oa_kingdoms_battle_renderer(pointer 2 241 ${oa_replay_pointer})
      oa_kingdoms_battle_renderer(walking 2 241 ${oa_replay_walking})
      oa_kingdoms_battle_renderer(stationary 2 241 ${oa_replay_stationary})
      oa_kingdoms_battle_renderer(construction 40 264 ${oa_replay_construction})
      oa_kingdoms_battle_renderer(complete 70 564 ${oa_replay_complete})
      oa_kingdoms_battle_renderer(builder 2 241 ${oa_replay_builder})
      oa_kingdoms_battle_renderer(health 40 264 ${oa_replay_health})
      oa_kingdoms_battle_renderer(selected 2 241 ${oa_replay_selected})
      oa_kingdoms_battle_renderer(product 3 210 ${oa_replay_product})
      oa_kingdoms_battle_renderer(drag 2 241 ${oa_replay_drag})
      oa_kingdoms_battle_renderer(flight 0 805 ${oa_replay_flight})
      oa_kingdoms_battle_renderer(hit 0 805 ${oa_replay_hit})
      oa_kingdoms_battle_renderer(wall 6 321 ${oa_replay_wall})
      oa_kingdoms_battle_renderer(tower 30 241 ${oa_replay_tower})
      oa_kingdoms_battle_renderer(destruct 1 241 ${oa_replay_destruct})
      oa_kingdoms_battle_renderer(fire 0 805 ${oa_replay_fire})
      oa_kingdoms_battle_renderer(gate 2 797 ${oa_replay_gate})
      oa_kingdoms_battle_renderer(wreck 0 801 ${oa_replay_wreck})
      foreach(scene IN ITEMS aramon taros factory factory-late siege duel remains ruins
          lightning victory defeat victory-close defeat-close alkhest
          darien darien-selection darien-shots darien-death darien-wreck)
        oa_add_kingdoms_battle_snapshot(native-kingdoms-${scene}-${mode} ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_battle.py"
          ${scene} "${oa_setup_path}" ${renderer} ${check} ${backends} --
          $<TARGET_FILE:oa-game> --game kingdoms --headless-check --skip-intro --mute)
      endforeach()
      oa_add_kingdoms_native_check(native-kingdoms-renderer-${mode} ${oa_kingdoms_start_check}
        --status 0 ${outputs} --home "${path}-home" ${oa_kingdoms_window}
        --picture "${path}.ppm" --size 1280x960 ${digest}
        -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
        --terrain "Abnar's Terrace" --renderer=${renderer} ${check} --snapshot "${path}.ppm")
    endfunction()
    oa_kingdoms_ground_renderer(software "software")
    oa_kingdoms_ground_renderer(hardware-2d "SDL software texture")
    oa_kingdoms_ground_renderer(legacy-3d "SDL software card executor")
    oa_kingdoms_ground_renderer(full-3d "SDL software card executor")
    oa_kingdoms_ground_renderer(legacy-3d-turned "live GPU" "CPU depth fallback")
    oa_kingdoms_ground_renderer(full-3d-turned "live GPU" "CPU depth fallback")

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
      cmake_parse_arguments(PARSE_ARGV 3 check "HEADLESS" "" "OUTPUT;STEPS")
      # A value given in parts is one text: the parts hold no list separator.
      string(REPLACE ";" "" steps "${check_STEPS}")
      string(REPLACE ";" "" output "${check_OUTPUT}")
      set(input "${oa_kingdoms_checks}/${name}.json")
      file(WRITE "${input}" "{\"steps\": [${steps}]}\n")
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
        --snapshot "${shot}" --input-events "${input}")
      set(oa_kingdoms_menu_checks ${oa_kingdoms_menu_checks} native-kingdoms-${name}
        PARENT_SCOPE)
    endfunction()
    set(oa_kingdoms_capture_pointer
      "{\"frame\": 2, \"events\": [{\"kind\": \"pointer_move\", \"x\": 1, \"y\": 0}]}")
    oa_kingdoms_input_check(menu-pointer 2 6de38690accfed1bc1bd706f32f54894abc50ce3d2219b819d933b665997c5e1 STEPS "${oa_kingdoms_capture_pointer}")
    oa_kingdoms_input_check(menu-pointer-headless 2 6de38690accfed1bc1bd706f32f54894abc50ce3d2219b819d933b665997c5e1
      STEPS "${oa_kingdoms_capture_pointer}" HEADLESS)
    foreach(hover IN ITEMS
        "options:553:434:966ba0e1df673f9bd0ebe3a6e0d0666938de29cf87f75e16599de8168b101604"
        "exit:87:432:4cc1bd11170cf0e8e3752eeee34b5be33bef100e7265de158eb7de4712f474d6"
        "play-computer:121:298:cd9084f32f475b613ebad416aca2200ff956ba58d5c9e244535ca79d522e3147"
        "play-story:320:300:242d4958b99398de2a4d4dbf8b737db8c43eee1b5c85617c2c5459fda4168afa"
        "play-player:518:300:cddca5b2d6e6c44476d92842a75c9eb08b6fb433f875064f4c545d61567305d9"
        "credits:159:107:bfa5549a3c4163af19ddc49dbc81ce90b9539bdc6d12753c8049823bbf18c9e8")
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
    oa_kingdoms_input_check(menu-exit-pressed 3 5a2e523eacc7c651cdc1e9b719f64b0692fbb4781dcc44bfffe2bf43b423815c STEPS
      "${oa_kingdoms_onto_exit}, {\"frame\": 2, \"events\": [{\"kind\": \"button_down\"}]}")
    oa_kingdoms_input_check(menu-exit-dragged-off 5 6d93cf7f782fc987011e8dcd01994b66fdf522c41f61554a00814a184ea75534 STEPS
      "${oa_kingdoms_onto_exit}, {\"frame\": 2, \"events\": [{\"kind\": \"button_down\"}]}, "
      "{\"frame\": 3, \"events\": [{\"kind\": \"pointer_move\", \"x\": 300, \"y\": 300}]}, "
      "{\"frame\": 4, \"events\": [{\"kind\": \"button_up\"}]}")
    oa_kingdoms_input_check(menu-escape 3 4cc1bd11170cf0e8e3752eeee34b5be33bef100e7265de158eb7de4712f474d6 STEPS
      "${oa_kingdoms_onto_exit}, {\"frame\": 2, \"events\": [{\"kind\": \"key_down\", "
      "\"scancode\": 41, \"keycode\": 27}, {\"kind\": \"key_up\", \"scancode\": 41, "
      "\"keycode\": 27}]}")
    oa_kingdoms_input_check(menu-options-cancel 6 41e864f3bba8be55be43eb9573c223f9851fb94e3dd167c25f6dca724f4b415c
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
    oa_kingdoms_input_check(menu-options 10 41e864f3bba8be55be43eb9573c223f9851fb94e3dd167c25f6dca724f4b415c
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
    oa_kingdoms_input_check(menu-pause-options 10 41e864f3bba8be55be43eb9573c223f9851fb94e3dd167c25f6dca724f4b415c
      HEADLESS OUTPUT "OA screen f2menusingleplayer\nGame information preview page gamesettings\n"
      "Game information closed\nOptions page interfaceoptions\nOptions cancelled\n"
      "OA screen mainmenu1\n"
      STEPS
      "{\"frame\":2,\"events\":[{\"kind\":\"pad_down\",\"button\":\"start\"}]}, "
      "{\"frame\":3,\"events\":[{\"kind\":\"button_down\",\"x\":188,\"y\":137},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":4,\"events\":[{\"kind\":\"button_down\",\"x\":334,\"y\":119},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":5,\"events\":[{\"kind\":\"button_down\",\"x\":476,\"y\":350},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":6,\"events\":[{\"kind\":\"button_down\",\"x\":104,\"y\":138},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":7,\"events\":[{\"kind\":\"button_down\",\"x\":139,\"y\":369},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":8,\"events\":[{\"kind\":\"button_down\",\"x\":450,\"y\":210},{\"kind\":\"button_up\"}]}, "
      "{\"frame\":9,\"events\":[{\"kind\":\"pointer_move\",\"x\":320,\"y\":300}]}")
    # The installed Options button opens the game dialog. Ctrl+, opens OA Settings.
    oa_kingdoms_input_check(menu-options-return 6 41e864f3bba8be55be43eb9573c223f9851fb94e3dd167c25f6dca724f4b415c
      OUTPUT "OA screen oa_settings\nOA screen mainmenu1\n"
      STEPS "{\"frame\": 2, \"events\": [{\"kind\": \"key_down\", \"scancode\": 224, \"keycode\": 1073742048}]}, "
      "{\"frame\": 3, \"events\": [{\"kind\": \"key_down\", \"scancode\": 54, \"keycode\": 44}, "
      "{\"kind\": \"key_up\", \"scancode\": 54, \"keycode\": 44}, "
      "{\"kind\": \"key_up\", \"scancode\": 224, \"keycode\": 1073742048}]}, "
      "{\"frame\": 4, \"events\": [{\"kind\": \"key_down\", \"scancode\": 41, \"keycode\": 27}, "
      "{\"kind\": \"key_up\", \"scancode\": 41, \"keycode\": 27}]}, "
      "{\"frame\": 5, \"events\": [{\"kind\": \"pointer_move\", \"x\": 320, \"y\": 300}]}")
    # Choose a player, unlock the book, turn both ways and read the briefing.
    oa_kingdoms_input_check(menu-adventure 13 6de38690accfed1bc1bd706f32f54894abc50ce3d2219b819d933b665997c5e1 HEADLESS
      OUTPUT
        "Opened campaign choice.\n"
        "Chapter takmission01_mt\n"
        "Chapter takmission02_mt\n"
        "Chapter takmission01_mt\n"
        "Mission movie\n"
        "LoadScreen\n"
        "Briefing\n"
        "GameInformation\nBriefing\nLoadScreen\n"
        "Chapter takmission01_mt\n"
        "MainMenu\n"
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
        "{\"frame\": 7, \"events\": [{\"kind\": \"pointer_move\", \"x\": 555, \"y\": 429}, {\"kind\": \"button_down\"}, {\"kind\": \"button_up\"}]}, "
        "{\"frame\": 8, \"events\": [{\"kind\": \"key_down\", \"scancode\": 41, \"keycode\": 27}, {\"kind\": \"key_up\", \"scancode\": 41, \"keycode\": 27}]}, "
        "{\"frame\": 9, \"events\": [{\"kind\": \"key_down\", \"scancode\": 59, \"keycode\": 1073741883}, {\"kind\": \"key_up\", \"scancode\": 59, \"keycode\": 1073741883}]}, "
        "{\"frame\": 10, \"events\": [{\"kind\": \"key_down\", \"scancode\": 59, \"keycode\": 1073741883}, {\"kind\": \"key_up\", \"scancode\": 59, \"keycode\": 1073741883}]}, "
        "{\"frame\": 11, \"events\": [{\"kind\": \"key_down\", \"scancode\": 41, \"keycode\": 27}, "
        "{\"kind\": \"key_up\", \"scancode\": 41, \"keycode\": 27}, "
        "{\"kind\": \"key_down\", \"scancode\": 41, \"keycode\": 27}, "
        "{\"kind\": \"key_up\", \"scancode\": 41, \"keycode\": 27}, "
        "{\"kind\": \"key_down\", \"scancode\": 41, \"keycode\": 27}, {\"kind\": \"key_up\", \"scancode\": 41, \"keycode\": 27}]}, "
        "{\"frame\": 12, \"events\": [{\"kind\": \"pointer_move\", \"x\": 77, \"y\": 425}, {\"kind\": \"button_down\"}, {\"kind\": \"button_up\"}]}, "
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
    oa_kingdoms_input_check(menu-exit-click-headless 10 4cc1bd11170cf0e8e3752eeee34b5be33bef100e7265de158eb7de4712f474d6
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
      endif()
    endif()
    foreach(check IN LISTS oa_kingdoms_menu_checks)
      if(TEST ${check})
        set_tests_properties(${check} PROPERTIES TIMEOUT 120)
      endif()
    endforeach()
  endif()
endif()
