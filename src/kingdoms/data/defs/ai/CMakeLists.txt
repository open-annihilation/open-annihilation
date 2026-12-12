# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms computer-player definitions. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-defs-ai src/ai.cpp)
add_library(oa::kingdoms::data::defs_ai ALIAS oa-kingdoms-data-defs-ai)
target_include_directories(oa-kingdoms-data-defs-ai PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-ai PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-defs-ai PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-ai-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-ai-test PRIVATE oa-kingdoms-data-defs-ai oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-ai COMMAND oa-kingdoms-data-defs-ai-test)
endif()
