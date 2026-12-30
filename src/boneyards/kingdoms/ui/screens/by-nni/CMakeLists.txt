# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The War Room's news, ladders and help: the two consoles of pages and their
# search. The multiplayer screens show them through WarRoomDialogue; the page
# itself is the one the profiles are shown in.
oa_add_module_library(oa-boneyards-kingdoms-ui-screens-by-nni src/contents_console.cpp
  src/standings.cpp
  PUBLIC oa-boneyards-screens oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-boneyards-kingdoms-ui-screens-by-profile oa-kingdoms-ui-gui oa-kingdoms-ui-language
    oa-platform-shims oa-data-languages oa-boneyards-client oa-options)

if(BUILD_TESTING)
  # The consoles over a service and installed files the test makes.
  oa_add_module_test(boneyards-kingdoms-contents-console tests/contents_console_test.cpp
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-nni oa-boneyards-kingdoms-ui-screens-by-profile
      oa-boneyards-client oa-formats-gui oa-formats-hpi oa-platform-shims oa-test-support
      oa-options)
  target_compile_definitions(oa-boneyards-kingdoms-contents-console-test PRIVATE
    "OA_FONTS_DIR=\"${OA_FONTS_DIR}\"")
  set_tests_properties(boneyards-kingdoms-contents-console PROPERTIES TIMEOUT 60)

  if(TARGET oa-game)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      oa_add_kingdoms_native_check(native-kingdoms-warroom-news
        ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_news.py"
        --game $<TARGET_FILE:oa-game>
        --replay "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/kingdoms_news.replay")
      if(TEST native-kingdoms-warroom-news)
        set_tests_properties(native-kingdoms-warroom-news PROPERTIES TIMEOUT 180)
      endif()
    endif()
  endif()
endif()
