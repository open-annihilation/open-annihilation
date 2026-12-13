# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms screen descriptions: a tree of controls in a token stream.
add_library(oa-formats-kingdoms-gui src/kingdoms_gui.cpp)
add_library(oa::formats::kingdoms_gui ALIAS oa-formats-kingdoms-gui)
target_include_directories(oa-formats-kingdoms-gui PUBLIC include)
target_link_libraries(oa-formats-kingdoms-gui PUBLIC oa-base-bytes PRIVATE oa-options)
target_compile_features(oa-formats-kingdoms-gui PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-kingdoms-gui-test tests/parse_test.cpp)
  target_link_libraries(oa-formats-kingdoms-gui-test PRIVATE oa-formats-kingdoms-gui oa-test-support oa-options)
  add_test(NAME kingdoms-gui COMMAND oa-formats-kingdoms-gui-test)

  add_executable(oa-formats-kingdoms-gui-trees-test tests/trees_test.cpp)
  target_link_libraries(oa-formats-kingdoms-gui-trees-test PRIVATE oa-formats-kingdoms-gui oa-formats-hpi
    oa-base-sha256 oa-test-support oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-gui-trees-data oa-formats-kingdoms-gui-trees-test)
  set_tests_properties(kingdoms-gui-trees-data PROPERTIES TIMEOUT 180)
endif()
