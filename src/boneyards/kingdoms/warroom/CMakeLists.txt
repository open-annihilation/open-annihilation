# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms' War Room extension and its session on the shared Rover client with
# the Kingdoms profile. Registered with oa_add_extension(... GAME kingdoms) in
# cmake/OaBoneyards.cmake; links oa-kingdoms-app-extension (never oa-kingdoms-app).
oa_add_module_library(oa-boneyards-kingdoms-warroom STATIC src/warroom.cpp
  src/warroom_extension.cpp
  PUBLIC oa-boneyards-screens oa-boneyards-kingdoms-crusades
    oa-boneyards-kingdoms-ui-screens-by-battles oa-boneyards-kingdoms-ui-screens-by-gatherings
    oa-boneyards-kingdoms-ui-screens-by-houses oa-boneyards-kingdoms-ui-screens-by-misc
    oa-boneyards-kingdoms-ui-screens-by-nni oa-boneyards-kingdoms-ui-screens-by-profile
    oa-boneyards-kingdoms-ui-screens-by-shell oa-boneyards-kingdoms-ui-screens-by-war
    oa-boneyards-kingdoms-ui-screens-by-meta oa-kingdoms-app-extension oa-app-shell-includes
    oa-boneyards-extension-shared
  PRIVATE oa-app-content oa-ui-game-switch oa-app-shell-web-address oa-boneyards-client
    oa-boneyards-kingdoms-launch oa-boneyards-kingdoms-report oa-boneyards-rover
    oa-formats-hpi oa-kingdoms-netgame-launch oa-ui-settings oa-base-game-loop oa-platform-preferences
    oa-platform-shims oa-platform-text-font oa-options)

if(BUILD_TESTING)
  # The pages' fonts stand beside the program, as they do beside the game.
  function(oa_warroom_page_fonts program folder)
    set_target_properties(${program} PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${folder}")
    set_property(GLOBAL PROPERTY OA_TEXT_FONT_STAGE_FOLLOWS_${program}
      COMMAND ${CMAKE_COMMAND} -E copy_directory "${OA_FONTS_DIR}" "$<TARGET_FILE_DIR:${program}>/fonts")
    oa_copy_text_fonts(${program} "$<TARGET_FILE_DIR:${program}>")
  endfunction()

  oa_add_module_test(boneyards-kingdoms-warroom tests/warroom_session_test.cpp
    PRIVATE oa-boneyards-kingdoms-warroom oa-app-shell-web-address oa-boneyards-kingdoms-launch
      oa-boneyards-client oa-boneyards-rover oa-kingdoms-netgame-launch oa-formats-png
      oa-platform-preferences oa-platform-shims oa-test-support oa-kingdoms-core-game
      oa-ui-game-switch oa-ui-settings oa-options)
  target_compile_definitions(oa-boneyards-kingdoms-warroom-test PRIVATE
    "OA_KINGDOMS_WARROOM_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\"")
  oa_warroom_page_fonts(oa-boneyards-kingdoms-warroom-test session)
  set_tests_properties(boneyards-kingdoms-warroom PROPERTIES TIMEOUT 60)
  oa_add_module_test(boneyards-kingdoms-warroom-battles tests/battles_replay_test.cpp
    PRIVATE oa-boneyards-kingdoms-warroom oa-boneyards-client oa-boneyards-rover oa-platform-shims
      oa-test-support oa-options)
  target_compile_definitions(oa-boneyards-kingdoms-warroom-battles-test PRIVATE
    "OA_KINGDOMS_WARROOM_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\"")
  set_tests_properties(boneyards-kingdoms-warroom-battles PROPERTIES TIMEOUT 60)

  # The dialogues in the running game, each over a recorded session.
  if(TARGET oa-kingdoms-app)
    function(oa_warroom_in_game_program program folder)
      target_link_libraries(${program}
        PRIVATE oa-kingdoms-app oa-boneyards-kingdoms-warroom oa-boneyards-client oa-platform-shims
          oa-test-support oa-test-game-data oa-options)
      if(OA_BUILD_PLATFORM)
        target_link_libraries(${program} PRIVATE oa-app-shell-render-host oa-app-render-pattern)
      endif()
      target_compile_definitions(${program} PRIVATE
        "OA_KINGDOMS_WARROOM_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\""
        "OA_PROFILES_REPLAY=\"${CMAKE_CURRENT_SOURCE_DIR}/../ui/screens/by-profile/tests/data/profiles.replay\"")
      oa_warroom_page_fonts(${program} ${folder})
    endfunction()

    oa_add_module_test(kingdoms-warroom-profiles-data tests/warroom_profiles_test.cpp)
    oa_warroom_in_game_program(oa-kingdoms-warroom-profiles-data-test profiles)

    add_executable(oa-boneyards-kingdoms-warroom-battles-data-test tests/warroom_battles_test.cpp)
    oa_warroom_in_game_program(oa-boneyards-kingdoms-warroom-battles-data-test battles)
    add_test(NAME kingdoms-warroom-battles-data
      COMMAND oa-boneyards-kingdoms-warroom-battles-data-test requests)
    add_test(NAME kingdoms-warroom-battles-marks-data
      COMMAND oa-boneyards-kingdoms-warroom-battles-data-test marks)
    add_test(NAME kingdoms-warroom-battles-lists-data
      COMMAND oa-boneyards-kingdoms-warroom-battles-data-test lists)

    oa_add_module_test(kingdoms-warroom-movies-data tests/warroom_movies_test.cpp)
    oa_warroom_in_game_program(oa-kingdoms-warroom-movies-data-test movies)

    oa_add_module_test(kingdoms-warroom-houses-data tests/warroom_houses_test.cpp
      PRIVATE oa-boneyards-kingdoms-ui-screens-by-war-stage oa-platform-text-font)
    oa_warroom_in_game_program(oa-kingdoms-warroom-houses-data-test houses)
    if(OA_BUILD_PLATFORM)
      # A static link reads in order: the fixture, the game library it uses, the
      # renderer host that library reaches, and the host's pattern.
      target_link_libraries(oa-kingdoms-warroom-houses-data-test PRIVATE
        oa-kingdoms-app-multiplayer-fixture oa-kingdoms-app oa-app-shell-render-host
        oa-app-render-pattern)
    endif()

    oa_add_module_test(kingdoms-warroom-news-data tests/warroom_news_test.cpp
      PRIVATE oa-boneyards-kingdoms-ui-screens-by-war-stage oa-platform-text-font)
    oa_warroom_in_game_program(oa-kingdoms-warroom-news-data-test news)
    target_compile_definitions(oa-kingdoms-warroom-news-data-test PRIVATE
      "OA_NEWS_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/../ui/screens/by-nni/tests/data\"")
    if(OA_BUILD_PLATFORM)
      # In the order the houses' program links them.
      target_link_libraries(oa-kingdoms-warroom-news-data-test PRIVATE
        oa-kingdoms-app-multiplayer-fixture oa-kingdoms-app oa-app-shell-render-host
        oa-app-render-pattern)
    endif()

    # Two players of one program meet here, each on an address of its own.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      oa_add_module_test(kingdoms-warroom-private-entries-data tests/private_entries_test.cpp
        PRIVATE oa-kingdoms-app-visitor-fixture oa-kingdoms-app-multiplayer-fixture
          oa-platform-preferences)
      oa_warroom_in_game_program(oa-kingdoms-warroom-private-entries-data-test private-entries)
      if(OA_BUILD_PLATFORM)
        # In the order the houses' program links them.
        target_link_libraries(oa-kingdoms-warroom-private-entries-data-test PRIVATE
          oa-kingdoms-app-visitor-fixture oa-kingdoms-app-multiplayer-fixture oa-kingdoms-app oa-app-shell-render-host
          oa-app-render-pattern)
      endif()
      set_tests_properties(kingdoms-warroom-private-entries-data PROPERTIES TIMEOUT 180
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      oa_kingdoms_game_data_tests(kingdoms-warroom-private-entries-data)
    endif()

    foreach(test IN ITEMS kingdoms-warroom-profiles-data
        kingdoms-warroom-movies-data
        kingdoms-warroom-houses-data kingdoms-warroom-news-data
        kingdoms-warroom-battles-data
        kingdoms-warroom-battles-marks-data kingdoms-warroom-battles-lists-data)
      oa_kingdoms_game_data_tests(${test})
      set_tests_properties(${test} PROPERTIES TIMEOUT 180)
      set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT
        "SDL_VIDEO_DRIVER=dummy" "SDL_AUDIO_DRIVER=dummy" "SDL_RENDER_DRIVER=software")
    endforeach()
    # A battle hosted from the dialogue opens its room. On Linux the room
    # takes an address of its own, so other room tests can run beside it.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      set_property(TEST kingdoms-warroom-battles-data APPEND PROPERTY ENVIRONMENT
        "OA_KINGDOMS_BIND_ADDRESS=127.91.0.1")
    else()
      set_property(TEST kingdoms-warroom-battles-data APPEND PROPERTY ENVIRONMENT
        "OA_KINGDOMS_BIND_ADDRESS=127.0.0.1")
    endif()
    oa_kingdoms_hosting_checks(kingdoms-warroom-battles-data)
  endif()

  # Logs in to a live War Room when OA_BY_LIVE_SERVER, OA_BY_USER and
  # OA_BY_PASSWORD are set, and skips otherwise.
  oa_add_module_test(kingdoms-warroom-live-login tests/live/login_test.cpp
    PRIVATE oa-boneyards-kingdoms-warroom oa-boneyards-kingdoms-launch oa-boneyards-client
      oa-boneyards-tests-installs oa-boneyards-rover oa-kingdoms-netgame-launch
      oa-platform-preferences oa-platform-shims oa-platform-text-font oa-options)
  set_tests_properties(kingdoms-warroom-live-login PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
  if(OA_KINGDOMS_GAME_DIR)
    set_property(TEST kingdoms-warroom-live-login APPEND PROPERTY ENVIRONMENT
      "OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
  endif()

  if(TARGET oa-game)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      oa_add_kingdoms_native_check(native-kingdoms-warroom-entry
        ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_warroom_entry.py"
        --game $<TARGET_FILE:oa-game>
        --replay "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/kingdoms_warroom_entry.replay"
        --refused "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/kingdoms_warroom_refused.replay"
        --battles "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/kingdoms_battles.replay")
      if(TEST native-kingdoms-warroom-entry)
        set_tests_properties(native-kingdoms-warroom-entry PROPERTIES TIMEOUT 300)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
          set_property(TEST native-kingdoms-warroom-entry APPEND PROPERTY ENVIRONMENT
            "OA_KINGDOMS_BIND_ADDRESS=127.92.0.1")
        else()
          set_property(TEST native-kingdoms-warroom-entry APPEND PROPERTY ENVIRONMENT
            "OA_KINGDOMS_BIND_ADDRESS=127.0.0.1")
        endif()
      endif()
      oa_kingdoms_hosting_checks(native-kingdoms-warroom-entry)
      oa_add_kingdoms_native_check(native-kingdoms-warroom-update
        ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_warroom_update.py"
        $<TARGET_FILE:oa-game>)
      if(TEST native-kingdoms-warroom-update)
        set_tests_properties(native-kingdoms-warroom-update PROPERTIES TIMEOUT 600)
      endif()
      oa_add_kingdoms_native_check(native-kingdoms-houses
        ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_houses.py"
        --game $<TARGET_FILE:oa-game>
        --replay "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/kingdoms_houses.replay"
        --create "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/kingdoms_house_create.replay"
        --no-side "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/kingdoms_no_side.replay")
      if(TEST native-kingdoms-houses)
        set_tests_properties(native-kingdoms-houses PROPERTIES TIMEOUT 300)
      endif()
      # Two pairs of two copies, each pair at two window sizes.
      oa_add_kingdoms_native_check(native-kingdoms-house-members
        ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_house_members.py"
        --game $<TARGET_FILE:oa-game>)
      if(TEST native-kingdoms-house-members)
        set_tests_properties(native-kingdoms-house-members PROPERTIES TIMEOUT 300 PROCESSORS 4)
      endif()
      add_test(NAME kingdoms-warroom-live-battle
        COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/live/live_battle.py"
          --game $<TARGET_FILE:oa-game>
          --work "${CMAKE_CURRENT_BINARY_DIR}/kingdoms-warroom-live")
      set_tests_properties(kingdoms-warroom-live-battle PROPERTIES
        TIMEOUT 600 SKIP_RETURN_CODE 77)
      # A battle one machine loads slowly, and one the joiner leaves while it loads.
      add_test(NAME kingdoms-warroom-live-slow
        COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/live/live_battle.py" --slow
          --game $<TARGET_FILE:oa-game>
          --work "${CMAKE_CURRENT_BINARY_DIR}/kingdoms-warroom-live-slow")
      add_test(NAME kingdoms-warroom-live-leaver
        COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/live/live_battle.py" --leaver
          --game $<TARGET_FILE:oa-game>
          --work "${CMAKE_CURRENT_BINARY_DIR}/kingdoms-warroom-live-leaver")
      set_tests_properties(kingdoms-warroom-live-slow kingdoms-warroom-live-leaver PROPERTIES
        TIMEOUT 600 SKIP_RETURN_CODE 77)
      # One turn of the Crusades with the same accounts, so never beside the battle.
      add_test(NAME kingdoms-warroom-live-turn
        COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/live/live_battle.py" --turn
          --game $<TARGET_FILE:oa-game>
          --work "${CMAKE_CURRENT_BINARY_DIR}/kingdoms-warroom-live-turn")
      # The service counts a battle of ten minutes and more.
      set_tests_properties(kingdoms-warroom-live-turn PROPERTIES
        TIMEOUT 1200 SKIP_RETURN_CODE 77)
      # The life of a house, with the same accounts.
      add_test(NAME kingdoms-warroom-live-houses
        COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/live/live_houses.py"
          --game $<TARGET_FILE:oa-game>)
      set_tests_properties(kingdoms-warroom-live-houses PROPERTIES
        TIMEOUT 300 SKIP_RETURN_CODE 77)
      # Total Annihilation's battle with the same accounts, over the multiplayer install.
      if(IS_DIRECTORY "${OA_LAUNCHER_GAME_DIR}")
        add_test(NAME boneyards-live-battle
          COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/live/live_totala.py"
            --game $<TARGET_FILE:oa-game>
            --game-dir "${OA_LAUNCHER_GAME_DIR}"
            --mod-dir "${CMAKE_BINARY_DIR}/coreprime"
            --work "${CMAKE_CURRENT_BINARY_DIR}/boneyards-live-battle")
        set_tests_properties(boneyards-live-battle PROPERTIES
          TIMEOUT 600 SKIP_RETURN_CODE 77 RESOURCE_LOCK kingdoms-live-accounts)
      endif()
      set_tests_properties(kingdoms-warroom-live-login kingdoms-warroom-live-battle
        kingdoms-warroom-live-turn kingdoms-warroom-live-houses
        kingdoms-warroom-live-slow kingdoms-warroom-live-leaver
        PROPERTIES RESOURCE_LOCK kingdoms-live-accounts)
      # A live battle needs both the accounts and the local game listener.
      oa_kingdoms_hosting_checks(kingdoms-warroom-live-battle kingdoms-warroom-live-turn
        kingdoms-warroom-live-slow kingdoms-warroom-live-leaver boneyards-live-battle)
      if(OA_KINGDOMS_GAME_DIR)
        set_property(TEST kingdoms-warroom-live-battle kingdoms-warroom-live-turn
          kingdoms-warroom-live-houses kingdoms-warroom-live-slow kingdoms-warroom-live-leaver
          APPEND PROPERTY ENVIRONMENT
          "OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
      endif()
    endif()
  endif()
endif()
