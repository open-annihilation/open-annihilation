# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The picture a Kingdoms frame is drawn into. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-present-surface src/surface.cpp)
add_library(oa::kingdoms::present::surface ALIAS oa-kingdoms-present-surface)
target_include_directories(oa-kingdoms-present-surface PUBLIC include)
target_link_libraries(oa-kingdoms-present-surface PRIVATE oa-options)
target_compile_features(oa-kingdoms-present-surface PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-surface-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-present-surface-test PRIVATE oa-kingdoms-present-surface oa-test-support oa-options)
  add_test(NAME kingdoms-present-surface COMMAND oa-kingdoms-present-surface-test)
endif()
