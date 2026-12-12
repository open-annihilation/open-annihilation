# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Darien Crusades pages in the War Room. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-kingdoms-ui-screens-by-meta src/by_meta.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_meta ALIAS oa-boneyards-kingdoms-ui-screens-by-meta)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-meta PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-meta PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-meta PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-meta-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-meta-test PRIVATE oa-boneyards-kingdoms-ui-screens-by-meta oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-ui-screens-by-meta COMMAND oa-boneyards-kingdoms-ui-screens-by-meta-test)
endif()
