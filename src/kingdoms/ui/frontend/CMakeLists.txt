# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms menus outside a battle. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-frontend src/frontend.cpp)
add_library(oa::kingdoms::ui::frontend ALIAS oa-kingdoms-ui-frontend)
target_include_directories(oa-kingdoms-ui-frontend PUBLIC include)
target_link_libraries(oa-kingdoms-ui-frontend PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-frontend PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-frontend-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-frontend-test PRIVATE oa-kingdoms-ui-frontend oa-test-support oa-options)
  add_test(NAME kingdoms-ui-frontend COMMAND oa-kingdoms-ui-frontend-test)
endif()
