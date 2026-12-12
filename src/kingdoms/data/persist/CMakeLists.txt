# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Saved Kingdoms games. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-persist src/persist.cpp)
add_library(oa::kingdoms::data::persist ALIAS oa-kingdoms-data-persist)
target_include_directories(oa-kingdoms-data-persist PUBLIC include)
target_link_libraries(oa-kingdoms-data-persist PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-persist PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-persist-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-persist-test PRIVATE oa-kingdoms-data-persist oa-test-support oa-options)
  add_test(NAME kingdoms-data-persist COMMAND oa-kingdoms-data-persist-test)
endif()
