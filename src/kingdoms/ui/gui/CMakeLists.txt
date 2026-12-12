# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms screen widgets. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-gui src/gui.cpp)
add_library(oa::kingdoms::ui::gui ALIAS oa-kingdoms-ui-gui)
target_include_directories(oa-kingdoms-ui-gui PUBLIC include)
target_link_libraries(oa-kingdoms-ui-gui PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-gui PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-gui-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-test PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  add_test(NAME kingdoms-ui-gui COMMAND oa-kingdoms-ui-gui-test)
endif()
