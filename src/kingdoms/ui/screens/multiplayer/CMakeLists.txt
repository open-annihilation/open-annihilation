# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms multiplayer setup screens. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-screens-multiplayer src/multiplayer.cpp)
add_library(oa::kingdoms::ui::screens_multiplayer ALIAS oa-kingdoms-ui-screens-multiplayer)
target_include_directories(oa-kingdoms-ui-screens-multiplayer PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-multiplayer PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-screens-multiplayer PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-multiplayer-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-multiplayer-test PRIVATE oa-kingdoms-ui-screens-multiplayer oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-multiplayer COMMAND oa-kingdoms-ui-screens-multiplayer-test)
endif()
