# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms main menu, its movies and its choices.
add_library(oa-kingdoms-ui-screens-mainmenu src/mainmenu.cpp src/menu_movie.cpp)
add_library(oa::kingdoms::ui::screens_mainmenu ALIAS oa-kingdoms-ui-screens-mainmenu)
target_include_directories(oa-kingdoms-ui-screens-mainmenu PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-mainmenu PUBLIC oa-kingdoms-core-ui oa-kingdoms-ui-frontend oa-formats-bink oa-formats-hpi oa-formats-gui oa-kingdoms-present-surface
  PRIVATE oa-options oa-base-text oa-kingdoms-present-palette oa-kingdoms-ui-gui oa-kingdoms-media-video)
target_compile_features(oa-kingdoms-ui-screens-mainmenu PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-mainmenu-test tests/mainmenu_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-mainmenu-test PRIVATE oa-kingdoms-ui-screens-mainmenu oa-test-support oa-options oa-kingdoms-ui-gui
    oa-test-game-data oa-kingdoms-present-palette)
  add_test(NAME kingdoms-ui-screens-mainmenu COMMAND oa-kingdoms-ui-screens-mainmenu-test)
  add_test(NAME kingdoms-ui-screens-mainmenu-data COMMAND oa-kingdoms-ui-screens-mainmenu-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-mainmenu-data)
endif()
