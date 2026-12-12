# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms definition text as the game applies it. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-tdf src/tdf.cpp)
add_library(oa::kingdoms::data::tdf ALIAS oa-kingdoms-data-tdf)
target_include_directories(oa-kingdoms-data-tdf PUBLIC include)
target_link_libraries(oa-kingdoms-data-tdf PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-tdf PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-tdf-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-tdf-test PRIVATE oa-kingdoms-data-tdf oa-test-support oa-options)
  add_test(NAME kingdoms-data-tdf COMMAND oa-kingdoms-data-tdf-test)
endif()
