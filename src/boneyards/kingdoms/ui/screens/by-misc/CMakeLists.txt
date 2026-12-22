# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The War Room's pages about the Darien Crusades: which installed page tells of
# the war or of a territory, and the fields the Crusades' answers give it. The
# skirmish screens find a map's package, which has the words that go with it.
add_library(oa-boneyards-kingdoms-ui-screens-by-misc src/territory_pages.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_misc ALIAS oa-boneyards-kingdoms-ui-screens-by-misc)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-misc PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-misc
  PUBLIC oa-boneyards-kingdoms-crusades oa-boneyards-kingdoms-ui-screens-by-meta
    oa-boneyards-kingdoms-ui-screens-by-profile oa-formats-hpi
  PRIVATE oa-base-text oa-kingdoms-ui-screens-skirmish oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-misc PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-misc-test tests/territory_pages_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-misc-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-misc oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-ui-screens-by-misc COMMAND oa-boneyards-kingdoms-ui-screens-by-misc-test)

  add_executable(oa-boneyards-kingdoms-ui-screens-by-misc-pages-test tests/installed_pages_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-misc-pages-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-misc oa-boneyards-html oa-boneyards-html-host-fonts
      oa-boneyards-platform-fonts oa-kingdoms-ui-screens-skirmish oa-kingdoms-present-palette
      oa-test-support oa-test-game-data oa-options)
  target_compile_definitions(oa-boneyards-kingdoms-ui-screens-by-misc-pages-test PRIVATE
    "OA_FONTS_DIR=\"${OA_FONTS_DIR}\"")
  add_test(NAME kingdoms-ui-screens-by-misc-data
    COMMAND oa-boneyards-kingdoms-ui-screens-by-misc-pages-test)
  set_tests_properties(kingdoms-ui-screens-by-misc-data PROPERTIES TIMEOUT 60)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-by-misc-data)
endif()
