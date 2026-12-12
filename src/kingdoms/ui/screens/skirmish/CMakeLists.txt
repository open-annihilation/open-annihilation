# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms skirmish setup screens. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-screens-skirmish src/skirmish.cpp)
add_library(oa::kingdoms::ui::screens_skirmish ALIAS oa-kingdoms-ui-screens-skirmish)
target_include_directories(oa-kingdoms-ui-screens-skirmish PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-skirmish PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-screens-skirmish PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-skirmish-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-skirmish-test PRIVATE oa-kingdoms-ui-screens-skirmish oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-skirmish COMMAND oa-kingdoms-ui-screens-skirmish-test)
endif()
