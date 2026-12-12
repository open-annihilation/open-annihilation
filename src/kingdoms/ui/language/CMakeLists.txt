# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The language a Kingdoms game shows. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-language src/language.cpp)
add_library(oa::kingdoms::ui::language ALIAS oa-kingdoms-ui-language)
target_include_directories(oa-kingdoms-ui-language PUBLIC include)
target_link_libraries(oa-kingdoms-ui-language PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-language PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-language-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-language-test PRIVATE oa-kingdoms-ui-language oa-test-support oa-options)
  add_test(NAME kingdoms-ui-language COMMAND oa-kingdoms-ui-language-test)
endif()
