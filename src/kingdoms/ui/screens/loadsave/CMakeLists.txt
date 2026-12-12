# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms load and save screens. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-screens-loadsave src/loadsave.cpp)
add_library(oa::kingdoms::ui::screens_loadsave ALIAS oa-kingdoms-ui-screens-loadsave)
target_include_directories(oa-kingdoms-ui-screens-loadsave PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-loadsave PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-screens-loadsave PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-loadsave-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-loadsave-test PRIVATE oa-kingdoms-ui-screens-loadsave oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-loadsave COMMAND oa-kingdoms-ui-screens-loadsave-test)
endif()
