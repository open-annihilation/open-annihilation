# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Which mods a Kingdoms game accepts. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-mods src/mods.cpp)
add_library(oa::kingdoms::data::mods ALIAS oa-kingdoms-data-mods)
target_include_directories(oa-kingdoms-data-mods PUBLIC include)
target_link_libraries(oa-kingdoms-data-mods PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-mods PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-mods-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-mods-test PRIVATE oa-kingdoms-data-mods oa-test-support oa-options)
  add_test(NAME kingdoms-data-mods COMMAND oa-kingdoms-data-mods-test)
endif()
