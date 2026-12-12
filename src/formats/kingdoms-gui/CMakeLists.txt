# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms screen descriptions. Registered empty; the behaviour is not here yet.
add_library(oa-formats-kingdoms-gui src/kingdoms_gui.cpp)
add_library(oa::formats::kingdoms_gui ALIAS oa-formats-kingdoms-gui)
target_include_directories(oa-formats-kingdoms-gui PUBLIC include)
target_link_libraries(oa-formats-kingdoms-gui PRIVATE oa-options)
target_compile_features(oa-formats-kingdoms-gui PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-kingdoms-gui-test tests/module_test.cpp)
  target_link_libraries(oa-formats-kingdoms-gui-test PRIVATE oa-formats-kingdoms-gui oa-test-support oa-options)
  add_test(NAME formats-kingdoms-gui COMMAND oa-formats-kingdoms-gui-test)
endif()
