# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms controls for a touch screen. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-touch src/touch.cpp)
add_library(oa::kingdoms::ui::touch ALIAS oa-kingdoms-ui-touch)
target_include_directories(oa-kingdoms-ui-touch PUBLIC include)
target_link_libraries(oa-kingdoms-ui-touch PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-touch PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-touch-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-touch-test PRIVATE oa-kingdoms-ui-touch oa-test-support oa-options)
  add_test(NAME kingdoms-ui-touch COMMAND oa-kingdoms-ui-touch-test)
endif()
