# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# 1-bit character drawing both games share. The frame and the font records
# are the caller's.
add_library(oa-ui-glyph-raster INTERFACE)
add_library(oa::ui::glyph_raster ALIAS oa-ui-glyph-raster)
target_include_directories(oa-ui-glyph-raster INTERFACE include)
target_link_libraries(oa-ui-glyph-raster INTERFACE oa-present-drawing)
target_compile_features(oa-ui-glyph-raster INTERFACE cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-ui-glyph-raster-test tests/glyph_raster_test.cpp)
  target_link_libraries(oa-ui-glyph-raster-test PRIVATE oa-ui-glyph-raster oa-test-support)
  add_test(NAME ui-glyph-raster COMMAND oa-ui-glyph-raster-test)
endif()
