# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms movie screens. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-screens-movies src/movies.cpp)
add_library(oa::kingdoms::ui::screens_movies ALIAS oa-kingdoms-ui-screens-movies)
target_include_directories(oa-kingdoms-ui-screens-movies PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-movies PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-screens-movies PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-movies-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-movies-test PRIVATE oa-kingdoms-ui-screens-movies oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-movies COMMAND oa-kingdoms-ui-screens-movies-test)
endif()
