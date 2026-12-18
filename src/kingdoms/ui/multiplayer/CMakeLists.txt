# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms multiplayer screens: command-line host names.
add_library(oa-kingdoms-ui-multiplayer src/multiplayer.cpp)
add_library(oa::kingdoms::ui::multiplayer ALIAS oa-kingdoms-ui-multiplayer)
target_include_directories(oa-kingdoms-ui-multiplayer PUBLIC include)
target_link_libraries(oa-kingdoms-ui-multiplayer PUBLIC oa-kingdoms-core-game oa-kingdoms-netgame-lobby)
target_compile_features(oa-kingdoms-ui-multiplayer PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-multiplayer-test tests/multiplayer_test.cpp)
  target_link_libraries(oa-kingdoms-ui-multiplayer-test PRIVATE oa-kingdoms-ui-multiplayer oa-test-support)
  add_test(NAME kingdoms-ui-multiplayer COMMAND oa-kingdoms-ui-multiplayer-test)

  add_executable(oa-kingdoms-ui-multiplayer-capture-test tests/capture_room_test.cpp)
  target_link_libraries(oa-kingdoms-ui-multiplayer-capture-test PRIVATE
    oa-kingdoms-netgame-lobby oa-netgame oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-ui-multiplayer-capture
    COMMAND oa-kingdoms-ui-multiplayer-capture-test)
  oa_kingdoms_corpus_tests(kingdoms-ui-multiplayer-capture)
endif()
