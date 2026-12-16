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
target_sources(oa-kingdoms-app PRIVATE src/terrain.cpp src/skirmish.cpp src/cinema.cpp src/loading.cpp)
add_library(oa::kingdoms::app ALIAS oa-kingdoms-app)
target_include_directories(oa-kingdoms-app PUBLIC include)
target_link_libraries(oa-kingdoms-app PUBLIC oa-app-shell-game PRIVATE oa-formats-hpi
  oa-formats-gui oa-formats-tsf oa-formats-jpeg oa-platform-shims oa-platform-preferences
  oa-options oa-ui-settings oa-kingdoms-ui-shell oa-kingdoms-present-output oa-kingdoms-present-surface
  oa-formats-gaf oa-formats-fnt oa-kingdoms-present-palette oa-present-drawing
  oa-app-automation-input oa-formats-json oa-kingdoms-core-ui oa-kingdoms-ui-gui
  oa-kingdoms-ui-frontend oa-kingdoms-ui-text oa-formats-ota oa-formats-tnt
  oa-kingdoms-ui-hud oa-kingdoms-data-languages
  oa-kingdoms-platform oa-kingdoms-data-campaign oa-kingdoms-ui-screens-movies oa-audio-output
  oa-kingdoms-data-defs-ai oa-kingdoms-data-defs-canbuild oa-kingdoms-data-defs-movement
  oa-kingdoms-present-terrain oa-kingdoms-present-terrain-cache
  oa-formats-palette-sets oa-kingdoms-data-defs-sides
  oa-kingdoms-data-defs-units oa-kingdoms-data-defs-features oa-kingdoms-sim-core
  oa::data::mission_bind oa-base-sha256 oa-base-bytes)
if(OA_BUILD_PLATFORM)
  target_link_libraries(oa-kingdoms-app PRIVATE oa-app-shell-render-host oa-ui-engine-settings
    oa-platform-render-probe oa-app-automation-device-events oa-platform-screen-reader
    oa-ui-kit SDL3::SDL3)
endif()
target_compile_features(oa-kingdoms-app PUBLIC cxx_std_20)
oa_add_game_start(kingdoms LIBRARY oa-kingdoms-app
  START oa::kingdoms::app::start_from_command_line HEADER oa/kingdoms/app/start.hpp)

if(BUILD_TESTING)
  # The renderer host's start-up test draws a known pattern whose processor
  # picture the program links (oa-app-render-pattern); a test links it too.
  set(oa_kingdoms_app_test_pattern)
  if(OA_BUILD_PLATFORM)
    set(oa_kingdoms_app_test_pattern oa-app-shell-render-host oa-app-render-pattern)
  endif()
  add_executable(oa-kingdoms-app-test tests/runtime_test.cpp)
  target_link_libraries(oa-kingdoms-app-test PRIVATE oa-kingdoms-app oa-formats-hpi oa-test-support oa-ui-settings
    oa-kingdoms-present-output oa-kingdoms-present-surface oa-platform-shims
    ${oa_kingdoms_app_test_pattern} oa-options oa-app-automation-input oa-formats-gui)
  add_test(NAME kingdoms-app COMMAND oa-kingdoms-app-test)
  # With the platform layer, the stand-in menu is also presented in a window
  # on SDL's dummy video driver and its software renderer, and the window
  # itself is tested: what it presents, read back from its renderer, its
  # texture filled again only when needed, its bars and its events.
  if(OA_BUILD_PLATFORM)
    target_compile_definitions(oa-kingdoms-app-test PRIVATE OA_KINGDOMS_TEST_WINDOW=1)
    target_include_directories(oa-kingdoms-app-test PRIVATE src)
    target_link_libraries(oa-kingdoms-app-test PRIVATE SDL3::SDL3 oa-kingdoms-ui-screens-movies
      oa-audio-output)
    set_tests_properties(kingdoms-app PROPERTIES
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
  endif()

  # Menu pictures, font loading and how many frames a run draws.
  add_executable(oa-kingdoms-app-controls-test tests/controls_test.cpp)
  target_include_directories(oa-kingdoms-app-controls-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-controls-test PRIVATE oa-kingdoms-app oa-formats-hpi
    oa-formats-gui oa-kingdoms-present-surface oa-test-support ${oa_kingdoms_app_test_pattern}
    oa-options)
  add_test(NAME kingdoms-app-controls COMMAND oa-kingdoms-app-controls-test)

  # The main menu's pointer and keys over its window records: what the
  # pointer hovers, presses and releases, the help line, the movie buttons'
  # hit boxes, Exit, the keys, and the input file's steps.
  add_executable(oa-kingdoms-app-input-test tests/menu_input_test.cpp)
  target_include_directories(oa-kingdoms-app-input-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-input-test PRIVATE oa-kingdoms-app oa-formats-gui
    oa-app-automation-input oa-ui-settings oa-test-support ${oa_kingdoms_app_test_pattern} oa-options)
  add_test(NAME kingdoms-app-input COMMAND oa-kingdoms-app-input-test)

  # The extension table's test. It is added here, with the app, because the
  # table is part of this target.
  add_executable(oa-kingdoms-app-extension-test tests/extension_table_test.cpp)
  target_link_libraries(oa-kingdoms-app-extension-test PRIVATE oa-kingdoms-app oa-test-support oa-platform-shims
    oa-options)
  add_test(NAME kingdoms-app-extension COMMAND oa-kingdoms-app-extension-test)

  add_executable(oa-kingdoms-app-data-test tests/install_test.cpp)
  target_link_libraries(oa-kingdoms-app-data-test PRIVATE oa-kingdoms-app oa-formats-hpi
    oa-test-support oa-test-game-data ${oa_kingdoms_app_test_pattern} oa-options)
  target_include_directories(oa-kingdoms-app-data-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-data-test PRIVATE oa-kingdoms-ui-screens-movies
    oa-formats-gui oa-audio-output oa-app-automation-input oa-ui-settings oa-kingdoms-ui-shell
    oa-platform-shims oa-platform-preferences oa-base-bytes oa-kingdoms-data-languages)
  add_test(NAME kingdoms-app-data COMMAND oa-kingdoms-app-data-test)
  oa_kingdoms_game_data_tests(kingdoms-app-data)
  set_tests_properties(kingdoms-app-data PROPERTIES TIMEOUT 180)
  if(OA_BUILD_PLATFORM)
    target_link_libraries(oa-kingdoms-app-data-test PRIVATE SDL3::SDL3)
    target_compile_definitions(oa-kingdoms-app-data-test PRIVATE OA_KINGDOMS_TEST_WINDOW=1)
    set_property(TEST kingdoms-app-data APPEND PROPERTY ENVIRONMENT
      "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")
  endif()

  # Either the installed bundle itself or the unpacked demo distribution.
  set(oa_kingdoms_demo "$ENV{OA_KINGDOMS_DEMO_DIR}")
  if(EXISTS "${oa_kingdoms_demo}/files/TA_Kingdoms_Demo/demo.hpi")
    string(APPEND oa_kingdoms_demo "/files/TA_Kingdoms_Demo")
  endif()
  add_executable(oa-kingdoms-app-demo-test tests/demo_test.cpp)
  target_include_directories(oa-kingdoms-app-demo-test PRIVATE src)
  target_link_libraries(oa-kingdoms-app-demo-test PRIVATE oa-kingdoms-app oa-formats-hpi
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
  # fails. A match it cannot play is refused by name, with status 2, before
  # anything is read, and writes no trace.
  find_package(Python3 COMPONENTS Interpreter QUIET)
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
      "pointer, and Exit ends the game. Credits plays over the menu.\n")
    set(oa_kingdoms_last
      "No skirmish, campaign, saved game or network game can be started.\n")
    file(WRITE "${oa_kingdoms_checks}/main-menu.txt" ${oa_kingdoms_menu}
      "The frame is presented in the window.\n" ${oa_kingdoms_last})
    file(WRITE "${oa_kingdoms_checks}/main-menu-headless.txt" ${oa_kingdoms_menu}
      "The frame is not presented: this run has no window.\n" ${oa_kingdoms_last})
    file(WRITE "${oa_kingdoms_checks}/refused-match.txt"
      "Kingdoms cannot do what --seed asks yet. This start takes only --game, "
      "--game-dir, --skip-intro, --mute, --preferences-file, --headless-check, --frames, "
      "--snapshot, --input-events, --terrain and --match-ticks.\n")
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
      -- $<TARGET_FILE:oa-game> --game kingdoms --headless-check --match-ticks 300 --seed 7
      --trace-digest "${oa_kingdoms_checks}/refused-match.trace")
    set(oa_kingdoms_menu_checks native-kingdoms-main-menu native-kingdoms-main-menu-folder
      native-kingdoms-refuses-match)

    # The empty pool and its two requested starts. The optional snapshot
    # stays a ground view. A blocked start never reports a simulation tick.
    set(oa_setup_report
      "Total Annihilation: Kingdoms\nArchives mounted: 16\n"
      "Terrain: Abnar's Terrace, 288x224 cells\nStartPos1: 37,190 cells\n"
      "Loading screen: 41% to 75%, movie picture 154 of 234\n"
      "Skirmish setup: 8 sides, 203 unit types, 31 feature types\n"
      "Unit pool: 1501 slots, 150 per seat, one spare\n"
      "Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells, raw XZ 38797312,199229440, "
      "definition ARAKING #14, max health 16000\n"
      "Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells, raw XZ 225443840,39845888, "
      "definition TARNECRO #125, max health 16000\n"
      "Setup SHA-256: 22498e86fdf3800132719a497ddb4b8feb5d3b7aee1ca580794e93f6e8ec02dc\n"
      "Match start blocked. Units placed: 0. No live positions, facings or health.\n")
    set(oa_pending_start
      "Pending: ui_start_match_loading prepare_seat net_init_named_seat "
      "defs_reload_unit_fbi defs_select_mission_units core_init_mission_state sim_open_map_script "
      "sim_init_seat_grids sim_alloc_seat_resources net_tick_player_status net_send_loaded_and_roster "
      "sim_marker_point sim_assign_unit_squad sim_bind_unit_script")
    set(oa_setup_path "${oa_kingdoms_checks}/skirmish")
    file(WRITE "${oa_setup_path}.txt" ${oa_setup_report}
      "Ticks run: 0 of 0. No simulation digest.\n" ${oa_pending_start} "\n")
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-setup ${oa_kingdoms_start_check}
      --status 2 --stdout "${oa_setup_path}.txt" --home "${oa_setup_path}-home"
      ${oa_kingdoms_window}
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
      --terrain "Abnar's Terrace" --match-ticks 0)
    file(WRITE "${oa_setup_path}-ticks.txt" ${oa_setup_report}
      "Ticks run: 0 of 200. No simulation digest.\n" ${oa_pending_start}
      " video_scale_display_clock sim_scan_live_units sim_step_shot_records\n"
      "View: 1280x960 at 0,2560 pixels\nColours: palettes/veruna.pcx\n"
      "Ground textures only. No match was started.\n")
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-ticks ${oa_kingdoms_start_check}
      --status 2 --stdout "${oa_setup_path}-ticks.txt" --home "${oa_setup_path}-ticks-home"
      ${oa_kingdoms_window} --picture "${oa_setup_path}.ppm" --size 1280x960
      --sha256 4ed2730ceda3367ac7e074cd25c2d24dfeae0bf510921d4c3492d10a5c9aad57
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute --headless-check
      --terrain "Abnar's Terrace" --match-ticks 200 --snapshot "${oa_setup_path}.ppm")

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
    oa_kingdoms_terrain_check(abnar "Abnar's Terrace" 288x224 37,190 0,2560 veruna
      4ed2730ceda3367ac7e074cd25c2d24dfeae0bf510921d4c3492d10a5c9aad57)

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
    set(oa_skirmish_usage
      "--match-ticks needs --headless-check and --terrain, one frame and no --input-events.")
    oa_kingdoms_terrain_refusal(no-map 2 "${oa_skirmish_usage}"
      --game kingdoms --headless-check --match-ticks 0)
    oa_kingdoms_terrain_refusal(match-window 2 "${oa_skirmish_usage}"
      --game kingdoms --terrain Castle --frames 1 --match-ticks 1)
    oa_kingdoms_terrain_refusal(missing 1 "Could not find maps/Absent Map.ota."
      --game kingdoms --headless-check --terrain "Absent Map")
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
    # Options clicked and a movie button pressed, each not available yet;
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
    oa_kingdoms_input_check(menu-not-available 6 7b8251cabf6aa63cfefcd5f3e41ade63dc4af5568d122e4586da681d6cc647b1
      OUTPUT "Options was clicked, which is not available yet.\n"
      "PlayStory was clicked, which is not available yet.\n"
      STEPS "{\"frame\": 2, \"events\": [{\"kind\": \"button_down\", \"x\": 553, \"y\": 434}]}, "
      "{\"frame\": 3, \"events\": [{\"kind\": \"button_up\"}]}, "
      "{\"frame\": 4, \"events\": [{\"kind\": \"button_down\", \"x\": 320, \"y\": 300}, "
      "{\"kind\": \"button_up\"}]}")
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
