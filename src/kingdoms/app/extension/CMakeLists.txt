# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Optional Kingdoms features plugged into the game shell. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-app-extension src/extension.cpp)
add_library(oa::kingdoms::app::extension ALIAS oa-kingdoms-app-extension)
target_include_directories(oa-kingdoms-app-extension PUBLIC include)
target_link_libraries(oa-kingdoms-app-extension PRIVATE oa-options)
target_compile_features(oa-kingdoms-app-extension PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-app-extension-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-app-extension-test PRIVATE oa-kingdoms-app-extension oa-test-support oa-options)
  add_test(NAME kingdoms-app-extension COMMAND oa-kingdoms-app-extension-test)
endif()
