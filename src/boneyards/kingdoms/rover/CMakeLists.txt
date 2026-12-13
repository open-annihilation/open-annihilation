# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms side of the online client. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-kingdoms-rover src/rover.cpp)
add_library(oa::boneyards::kingdoms_rover ALIAS oa-boneyards-kingdoms-rover)
target_include_directories(oa-boneyards-kingdoms-rover PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-rover PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-rover PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-rover-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-rover-test PRIVATE oa-boneyards-kingdoms-rover oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-rover COMMAND oa-boneyards-kingdoms-rover-test)
endif()
