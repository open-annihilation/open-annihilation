# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms interface records shared by the screens. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-core-ui src/ui.cpp)
add_library(oa::kingdoms::core::ui ALIAS oa-kingdoms-core-ui)
target_include_directories(oa-kingdoms-core-ui PUBLIC include)
target_link_libraries(oa-kingdoms-core-ui PRIVATE oa-options)
target_compile_features(oa-kingdoms-core-ui PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-core-ui-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-core-ui-test PRIVATE oa-kingdoms-core-ui oa-test-support oa-options)
  add_test(NAME kingdoms-core-ui COMMAND oa-kingdoms-core-ui-test)
endif()
