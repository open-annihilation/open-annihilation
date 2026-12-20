# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# War Room battles: Kingdoms' rules for the shared battle list and host
# panel, and the battle rows, panels and rank strip.
add_library(oa-boneyards-kingdoms-ui-screens-by-battles
  src/battle_views.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_battles ALIAS oa-boneyards-kingdoms-ui-screens-by-battles)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-battles PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-battles
  PUBLIC oa-boneyards-screens
  PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-battles PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-battles-test tests/battles_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-battles-test PRIVATE oa-boneyards-kingdoms-ui-screens-by-battles oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-ui-screens-by-battles COMMAND oa-boneyards-kingdoms-ui-screens-by-battles-test)
endif()
