# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms unit and feature models. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-present-model src/model.cpp)
add_library(oa::kingdoms::present::model ALIAS oa-kingdoms-present-model)
target_include_directories(oa-kingdoms-present-model PUBLIC include)
target_link_libraries(oa-kingdoms-present-model PRIVATE oa-options)
target_compile_features(oa-kingdoms-present-model PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-model-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-test PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-present-model COMMAND oa-kingdoms-present-model-test)
endif()
