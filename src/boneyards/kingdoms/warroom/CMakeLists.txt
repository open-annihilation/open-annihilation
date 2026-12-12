# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The War Room, where Kingdoms players meet before a battle. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-kingdoms-warroom src/warroom.cpp)
add_library(oa::boneyards::kingdoms_warroom ALIAS oa-boneyards-kingdoms-warroom)
target_include_directories(oa-boneyards-kingdoms-warroom PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-warroom PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-warroom PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-warroom-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-warroom-test PRIVATE oa-boneyards-kingdoms-warroom oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-warroom COMMAND oa-boneyards-kingdoms-warroom-test)
endif()
