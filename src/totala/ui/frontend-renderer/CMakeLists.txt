# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-ui-frontend-renderer src/frontend_renderer.cpp src/gadget_draw.cpp src/scroll_bars.cpp
  src/panel_shade.cpp src/game_text.cpp src/room_parts.cpp src/indexed_picture.cpp
  src/text_field.cpp)
add_library(oa::ui::frontend_renderer ALIAS oa-ui-frontend-renderer)
target_include_directories(oa-ui-frontend-renderer PUBLIC include)
target_link_libraries(oa-ui-frontend-renderer PUBLIC
  oa-ui-kit oa-formats-hpi oa-formats-fnt oa-ui-gui-layout oa-ui-gui-input oa-formats-gaf oa-present
  oa-ui-decoded oa-data-defs oa-options oa-base-threads PRIVATE oa-base-rand15 oa-base-text oa-data-languages
  oa-present-colour-vision oa-present-model)

add_executable(oa-render-main-menu EXCLUDE_FROM_ALL tools/render_main_menu.cpp)
target_link_libraries(oa-render-main-menu PRIVATE oa-ui-frontend-renderer)

if(BUILD_TESTING)
  add_executable(oa-frontend-renderer-test tests/frontend_renderer_test.cpp)
  target_link_libraries(oa-frontend-renderer-test PRIVATE oa-ui-frontend-renderer oa-data-languages)
  add_test(NAME frontend-renderer COMMAND oa-frontend-renderer-test)

  add_executable(oa-scroll-bars-test tests/scroll_bars_test.cpp)
  target_link_libraries(oa-scroll-bars-test PRIVATE oa-ui-frontend-renderer)
  add_test(NAME frontend-scroll-bars COMMAND oa-scroll-bars-test)

  # The main menu's picture against the base game's, the records an
  # overlay's band covers, undrawn buttons and the corners of OA's buttons,
  # all with made-up pictures and layouts.
  add_executable(oa-main-menu-art-test tests/main_menu_art_test.cpp)
  target_link_libraries(oa-main-menu-art-test PRIVATE oa-ui-frontend-renderer oa-options)
  add_test(NAME frontend-main-menu-art COMMAND oa-main-menu-art-test)

  add_executable(oa-gadget-draw-test tests/gadget_draw_test.cpp)
  target_link_libraries(oa-gadget-draw-test PRIVATE oa-ui-frontend-renderer)
  add_test(NAME frontend-gadget-draw COMMAND oa-gadget-draw-test)

  # Drawing without the game's art: fills, blends, bevels, outlines, text
  # and marks, placed and scaled from source pixels; with --data, text in the
  # installed game's fonts against the fonts' own drawing, and the letters
  # whose slots those fonts fill with their box.
  add_executable(oa-artless-draw-test tests/artless_test.cpp)
  target_link_libraries(oa-artless-draw-test PRIVATE oa-ui-frontend-renderer oa-options oa-test-game-data)
  add_test(NAME frontend-artless-draw COMMAND oa-artless-draw-test)
  oa_add_game_data_test(frontend-artless-draw-data oa-artless-draw-test --data)

  # A room's own parts: the canvas, the plain face, a plate drawn wider than
  # its art, the notch, the stamp, a lamp and a list's rows; with --data,
  # every part in the installed game's art over the skirmish setup.
  add_executable(oa-room-parts-test tests/room_parts_test.cpp)
  target_link_libraries(oa-room-parts-test PRIVATE oa-ui-frontend-renderer oa-formats-png
    oa-test-game-data)
  add_test(NAME frontend-room-parts COMMAND oa-room-parts-test)
  oa_add_game_data_test(frontend-room-parts-data oa-room-parts-test --data)

  # The installed game's MAINMENU.GUI, the one laid out for FrontendX, which
  # the main menu takes with no overlay drawn over it, and a mod folder's own.
  add_executable(oa-main-menu-layout-test tests/main_menu_layout_test.cpp)
  target_link_libraries(oa-main-menu-layout-test PRIVATE oa-ui-frontend-renderer oa-test-game-data
    oa-platform-preferences)
  oa_add_game_data_test(frontend-main-menu-layout oa-main-menu-layout-test)
  set_tests_properties(frontend-main-menu-layout PROPERTIES TIMEOUT 120)

  # The installed game's Arm pages and in-game menu laid out over the side
  # column's art: as load_screen loads them, reading only their GUI files.
  add_executable(oa-screen-art-test tests/screen_art_test.cpp)
  target_link_libraries(oa-screen-art-test PRIVATE oa-ui-frontend-renderer oa-test-game-data)
  oa_add_game_data_test(frontend-screen-art oa-screen-art-test)
  set_tests_properties(frontend-screen-art PROPERTIES TIMEOUT 120)
endif()
