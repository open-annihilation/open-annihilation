# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Darien Crusades, where Kingdoms players join a shared campaign. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-kingdoms-crusades src/crusades.cpp)
add_library(oa::boneyards::kingdoms_crusades ALIAS oa-boneyards-kingdoms-crusades)
target_include_directories(oa-boneyards-kingdoms-crusades PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-crusades PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-crusades PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-crusades-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-crusades-test PRIVATE oa-boneyards-kingdoms-crusades oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-crusades COMMAND oa-boneyards-kingdoms-crusades-test)
endif()
