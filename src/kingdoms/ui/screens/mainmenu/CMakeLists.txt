# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms main menu, its movies and its choices.
oa_add_module_library(oa-kingdoms-ui-screens-mainmenu src/mainmenu.cpp src/menu_movie.cpp
  PUBLIC oa-kingdoms-core-ui oa-kingdoms-ui-frontend oa-formats-bink oa-formats-hpi oa-formats-gui
    oa-kingdoms-present-surface
  PRIVATE oa-options oa-base-text oa-kingdoms-present-palette oa-kingdoms-ui-gui
    oa-kingdoms-media-video)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-screens-mainmenu tests/mainmenu_test.cpp
    PRIVATE oa-kingdoms-ui-screens-mainmenu oa-test-support oa-options oa-kingdoms-ui-gui
      oa-test-game-data oa-kingdoms-present-palette)
  add_test(NAME kingdoms-ui-screens-mainmenu-data COMMAND oa-kingdoms-ui-screens-mainmenu-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-mainmenu-data)
endif()
