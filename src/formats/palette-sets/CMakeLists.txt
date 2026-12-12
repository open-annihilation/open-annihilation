# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Palette tables that recolour Kingdoms pictures. Registered empty; the behaviour is not here yet.
add_library(oa-formats-palette-sets src/palette_sets.cpp)
add_library(oa::formats::palette_sets ALIAS oa-formats-palette-sets)
target_include_directories(oa-formats-palette-sets PUBLIC include)
target_link_libraries(oa-formats-palette-sets PRIVATE oa-options)
target_compile_features(oa-formats-palette-sets PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-palette-sets-test tests/module_test.cpp)
  target_link_libraries(oa-formats-palette-sets-test PRIVATE oa-formats-palette-sets oa-test-support oa-options)
  add_test(NAME formats-palette-sets COMMAND oa-formats-palette-sets-test)
endif()
