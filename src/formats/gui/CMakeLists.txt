# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms screen descriptions: a tree of controls in a token stream.
add_library(oa-formats-gui src/gui.cpp)
add_library(oa::formats::gui ALIAS oa-formats-gui)
target_include_directories(oa-formats-gui PUBLIC include)
target_link_libraries(oa-formats-gui PUBLIC oa-base-bytes PRIVATE oa-options)
target_compile_features(oa-formats-gui PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-gui-test tests/parse_test.cpp)
  target_link_libraries(oa-formats-gui-test PRIVATE oa-formats-gui oa-test-support oa-options)
  add_test(NAME formats-gui COMMAND oa-formats-gui-test)

  add_executable(oa-formats-gui-trees-test tests/trees_test.cpp)
  target_link_libraries(oa-formats-gui-trees-test PRIVATE oa-formats-gui oa-formats-hpi
    oa-base-sha256 oa-test-support oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-formats-gui-trees-data oa-formats-gui-trees-test)
  set_tests_properties(kingdoms-formats-gui-trees-data PROPERTIES TIMEOUT 180)
endif()
