# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms victory and defeat screens.
oa_add_module_library(oa-kingdoms-ui-screens-endgame src/endgame.cpp
  PUBLIC oa-kingdoms-ui-frontend oa-kingdoms-ui-gui oa-kingdoms-media-video
    oa-kingdoms-sim-scenario oa-kingdoms-netgame-lobby
  PRIVATE oa-formats-tdf oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-screens-endgame tests/endgame_test.cpp
    PRIVATE oa-kingdoms-present-surface oa-kingdoms-ui-screens-endgame oa-kingdoms-ui-hud
      oa-formats-gui oa-formats-hpi oa-test-support oa-test-game-data oa-options oa-kingdoms-app
      oa-formats-tdf)
  if(OA_BUILD_PLATFORM)
    target_link_libraries(oa-kingdoms-ui-screens-endgame-test PRIVATE oa-app-shell-render-host oa-app-render-pattern)
    # Settings, which its journey opens from the room, draws in the bundled fonts.
    oa_copy_text_fonts(oa-kingdoms-ui-screens-endgame-test
      "$<TARGET_FILE_DIR:oa-kingdoms-ui-screens-endgame-test>")
  endif()
  add_test(NAME kingdoms-ui-screens-endgame-data COMMAND oa-kingdoms-ui-screens-endgame-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-endgame-data)
endif()
