# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The War Room's pages about the Darien Crusades: which installed page tells of
# the war or of a territory, and the fields the Crusades' answers give it. The
# skirmish screens find a map's package, which has the words that go with it.
oa_add_module_library(oa-boneyards-kingdoms-ui-screens-by-misc src/territory_pages.cpp
  PUBLIC oa-boneyards-kingdoms-crusades oa-boneyards-kingdoms-ui-screens-by-meta
    oa-boneyards-kingdoms-ui-screens-by-profile oa-formats-hpi
  PRIVATE oa-base-text oa-kingdoms-ui-language oa-kingdoms-ui-screens-skirmish oa-options)

if(BUILD_TESTING)
  oa_add_module_test(boneyards-kingdoms-ui-screens-by-misc tests/territory_pages_test.cpp
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-misc oa-test-support oa-options)

  oa_add_module_test(kingdoms-ui-screens-by-misc-data tests/installed_pages_test.cpp
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-misc oa-boneyards-html oa-boneyards-html-host-fonts
      oa-boneyards-platform-fonts oa-kingdoms-ui-screens-skirmish oa-kingdoms-present-palette
      oa-test-support oa-test-game-data oa-options)
  target_compile_definitions(oa-kingdoms-ui-screens-by-misc-data-test PRIVATE
    "OA_FONTS_DIR=\"${OA_FONTS_DIR}\"")
  set_tests_properties(kingdoms-ui-screens-by-misc-data PROPERTIES TIMEOUT 60)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-by-misc-data)
endif()
