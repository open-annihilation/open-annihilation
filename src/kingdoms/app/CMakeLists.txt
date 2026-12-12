# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms game shell: startup, the running game and how it stops. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-app src/app.cpp)
add_library(oa::kingdoms::app ALIAS oa-kingdoms-app)
target_include_directories(oa-kingdoms-app PUBLIC include)
target_link_libraries(oa-kingdoms-app PRIVATE oa-options)
target_compile_features(oa-kingdoms-app PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-app-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-app-test PRIVATE oa-kingdoms-app oa-test-support oa-options)
  add_test(NAME kingdoms-app COMMAND oa-kingdoms-app-test)
endif()
