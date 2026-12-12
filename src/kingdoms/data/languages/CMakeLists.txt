# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms interface languages. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-languages src/languages.cpp)
add_library(oa::kingdoms::data::languages ALIAS oa-kingdoms-data-languages)
target_include_directories(oa-kingdoms-data-languages PUBLIC include)
target_link_libraries(oa-kingdoms-data-languages PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-languages PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-languages-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-languages-test PRIVATE oa-kingdoms-data-languages oa-test-support oa-options)
  add_test(NAME kingdoms-data-languages COMMAND oa-kingdoms-data-languages-test)
endif()
