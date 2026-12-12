# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms victory and defeat screens. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-screens-endgame src/endgame.cpp)
add_library(oa::kingdoms::ui::screens_endgame ALIAS oa-kingdoms-ui-screens-endgame)
target_include_directories(oa-kingdoms-ui-screens-endgame PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-endgame PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-screens-endgame PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-endgame-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-endgame-test PRIVATE oa-kingdoms-ui-screens-endgame oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-endgame COMMAND oa-kingdoms-ui-screens-endgame-test)
endif()
