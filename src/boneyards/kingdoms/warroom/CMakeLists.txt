# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms' War Room extension and its session on the shared Rover client with
# the Kingdoms profile. Registered with oa_add_extension(... GAME kingdoms) in
# cmake/OaBoneyards.cmake; links oa-kingdoms-app-extension (never oa-kingdoms-app).
add_library(oa-boneyards-kingdoms-warroom STATIC
  src/warroom.cpp
  src/warroom_extension.cpp)
add_library(oa::boneyards::kingdoms_warroom ALIAS oa-boneyards-kingdoms-warroom)
target_include_directories(oa-boneyards-kingdoms-warroom PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-warroom
  PUBLIC oa-boneyards-screens oa-boneyards-kingdoms-crusades
    oa-boneyards-kingdoms-ui-screens-by-battles oa-boneyards-kingdoms-ui-screens-by-gatherings
    oa-boneyards-kingdoms-ui-screens-by-houses oa-boneyards-kingdoms-ui-screens-by-misc
    oa-boneyards-kingdoms-ui-screens-by-nni oa-boneyards-kingdoms-ui-screens-by-profile
    oa-boneyards-kingdoms-ui-screens-by-shell
    oa-boneyards-kingdoms-ui-screens-by-war oa-boneyards-kingdoms-ui-screens-by-meta
    oa-kingdoms-app-extension oa-app-shell-includes oa-boneyards-extension-shared
  PRIVATE oa-app-content oa-ui-game-switch oa-app-shell-web-address oa-boneyards-client oa-boneyards-kingdoms-launch oa-boneyards-kingdoms-report
    oa-boneyards-rover oa-kingdoms-netgame-launch oa-ui-settings
    oa-base-game-loop oa-platform-preferences oa-platform-shims oa-platform-text-font oa-options)
target_compile_features(oa-boneyards-kingdoms-warroom PUBLIC cxx_std_20)

if(BUILD_TESTING)
  # The pages' fonts stand beside the program, as they do beside the game.
  function(oa_warroom_page_fonts program folder)
    set_target_properties(${program} PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${folder}")
    set_property(GLOBAL PROPERTY OA_TEXT_FONT_STAGE_FOLLOWS_${program}
      COMMAND ${CMAKE_COMMAND} -E copy_directory "${OA_FONTS_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/${folder}/fonts")
    oa_copy_text_fonts(${program} "${CMAKE_CURRENT_BINARY_DIR}/${folder}")
  endfunction()

  add_executable(oa-boneyards-kingdoms-warroom-test tests/warroom_session_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-warroom-test
    PRIVATE oa-boneyards-kingdoms-warroom oa-app-shell-web-address oa-boneyards-kingdoms-launch oa-boneyards-client
      oa-boneyards-rover oa-kingdoms-netgame-launch oa-formats-png oa-platform-preferences
      oa-platform-shims oa-test-support oa-kingdoms-core-game oa-ui-game-switch oa-ui-settings oa-options)
  target_compile_definitions(oa-boneyards-kingdoms-warroom-test PRIVATE
    "OA_KINGDOMS_WARROOM_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\"")
  oa_warroom_page_fonts(oa-boneyards-kingdoms-warroom-test session)
  add_test(NAME boneyards-kingdoms-warroom COMMAND oa-boneyards-kingdoms-warroom-test)
  set_tests_properties(boneyards-kingdoms-warroom PROPERTIES TIMEOUT 60)
  add_executable(oa-boneyards-kingdoms-warroom-battles-test tests/battles_replay_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-warroom-battles-test
    PRIVATE oa-boneyards-kingdoms-warroom oa-boneyards-client oa-boneyards-rover
      oa-platform-shims oa-test-support oa-options)
  target_compile_definitions(oa-boneyards-kingdoms-warroom-battles-test PRIVATE
    "OA_KINGDOMS_WARROOM_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\"")
  add_test(NAME boneyards-kingdoms-warroom-battles COMMAND oa-boneyards-kingdoms-warroom-battles-test)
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

    add_executable(oa-boneyards-kingdoms-warroom-profiles-data-test tests/warroom_profiles_test.cpp)
    oa_warroom_in_game_program(oa-boneyards-kingdoms-warroom-profiles-data-test profiles)
    add_test(NAME kingdoms-warroom-profiles-data
      COMMAND oa-boneyards-kingdoms-warroom-profiles-data-test)

    add_executable(oa-boneyards-kingdoms-warroom-battles-data-test tests/warroom_battles_test.cpp)
    oa_warroom_in_game_program(oa-boneyards-kingdoms-warroom-battles-data-test battles)
    add_test(NAME kingdoms-warroom-battles-data
      COMMAND oa-boneyards-kingdoms-warroom-battles-data-test requests)
    add_test(NAME kingdoms-warroom-battles-marks-data
      COMMAND oa-boneyards-kingdoms-warroom-battles-data-test marks)
    add_test(NAME kingdoms-warroom-battles-lists-data
      COMMAND oa-boneyards-kingdoms-warroom-battles-data-test lists)

    add_executable(oa-boneyards-kingdoms-warroom-movies-data-test tests/warroom_movies_test.cpp)
    oa_warroom_in_game_program(oa-boneyards-kingdoms-warroom-movies-data-test movies)
    add_test(NAME kingdoms-warroom-movies-data
      COMMAND oa-boneyards-kingdoms-warroom-movies-data-test)

    add_executable(oa-boneyards-kingdoms-warroom-houses-data-test tests/warroom_houses_test.cpp)
    oa_warroom_in_game_program(oa-boneyards-kingdoms-warroom-houses-data-test houses)
    target_link_libraries(oa-boneyards-kingdoms-warroom-houses-data-test
      PRIVATE oa-boneyards-kingdoms-ui-screens-by-war-stage oa-platform-text-font)
    if(OA_BUILD_PLATFORM)
      # A static link reads in order: the fixture, the game library it uses, the
      # renderer host that library reaches, and the host's pattern.
      target_link_libraries(oa-boneyards-kingdoms-warroom-houses-data-test PRIVATE
        oa-kingdoms-app-multiplayer-fixture oa-kingdoms-app oa-app-shell-render-host
        oa-app-render-pattern)
    endif()
    add_test(NAME kingdoms-warroom-houses-data
      COMMAND oa-boneyards-kingdoms-warroom-houses-data-test)

    add_executable(oa-boneyards-kingdoms-warroom-news-data-test tests/warroom_news_test.cpp)
    oa_warroom_in_game_program(oa-boneyards-kingdoms-warroom-news-data-test news)
    target_link_libraries(oa-boneyards-kingdoms-warroom-news-data-test
      PRIVATE oa-boneyards-kingdoms-ui-screens-by-war-stage oa-platform-text-font)
    target_compile_definitions(oa-boneyards-kingdoms-warroom-news-data-test PRIVATE
      "OA_NEWS_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/../ui/screens/by-nni/tests/data\"")
    if(OA_BUILD_PLATFORM)
      # In the order the houses' program links them.
      target_link_libraries(oa-boneyards-kingdoms-warroom-news-data-test PRIVATE
        oa-kingdoms-app-multiplayer-fixture oa-kingdoms-app oa-app-shell-render-host
        oa-app-render-pattern)
    endif()
    add_test(NAME kingdoms-warroom-news-data
      COMMAND oa-boneyards-kingdoms-warroom-news-data-test)

    # Two players of one program meet here, each on an address of its own.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      add_executable(oa-boneyards-kingdoms-private-entries-test tests/private_entries_test.cpp)
      oa_warroom_in_game_program(oa-boneyards-kingdoms-private-entries-test private-entries)
      target_link_libraries(oa-boneyards-kingdoms-private-entries-test
        PRIVATE oa-kingdoms-app-visitor-fixture oa-kingdoms-app-multiplayer-fixture oa-platform-preferences)
      if(OA_BUILD_PLATFORM)
        # In the order the houses' program links them.
        target_link_libraries(oa-boneyards-kingdoms-private-entries-test PRIVATE
          oa-kingdoms-app-visitor-fixture oa-kingdoms-app-multiplayer-fixture oa-kingdoms-app oa-app-shell-render-host
          oa-app-render-pattern)
      endif()
      add_test(NAME kingdoms-warroom-private-entries-data
        COMMAND oa-boneyards-kingdoms-private-entries-test)
      set_tests_properties(kingdoms-warroom-private-entries-data PROPERTIES TIMEOUT 180
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      oa_kingdoms_game_data_tests(kingdoms-warroom-private-entries-data)
    endif()

    foreach(test IN ITEMS kingdoms-warroom-profiles-data kingdoms-warroom-movies-data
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
    endif()
    oa_kingdoms_hosting_checks(kingdoms-warroom-battles-data)
  endif()

  # Logs in to a live War Room when OA_BY_LIVE_SERVER, OA_BY_USER and
  # OA_BY_PASSWORD are set, and skips otherwise.
  add_executable(oa-boneyards-kingdoms-warroom-live-login-test tests/live/login_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-warroom-live-login-test
    PRIVATE oa-boneyards-kingdoms-warroom oa-boneyards-kingdoms-launch oa-boneyards-client
      oa-boneyards-tests-installs
      oa-boneyards-rover oa-kingdoms-netgame-launch oa-platform-preferences
      oa-platform-shims oa-platform-text-font oa-options)
  add_test(NAME kingdoms-warroom-live-login
    COMMAND oa-boneyards-kingdoms-warroom-live-login-test)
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
      if(OA_KINGDOMS_GAME_DIR)
        set_property(TEST kingdoms-warroom-live-battle kingdoms-warroom-live-turn
          kingdoms-warroom-live-houses kingdoms-warroom-live-slow kingdoms-warroom-live-leaver
          APPEND PROPERTY ENVIRONMENT
          "OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
      endif()
    endif()
  endif()
endif()
