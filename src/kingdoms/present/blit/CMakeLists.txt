# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Copying Kingdoms pictures onto a 16-bit frame.
add_library(oa-kingdoms-present-blit src/blit.cpp)
add_library(oa::kingdoms::present::blit ALIAS oa-kingdoms-present-blit)
target_include_directories(oa-kingdoms-present-blit PUBLIC include)
target_link_libraries(oa-kingdoms-present-blit PUBLIC oa-kingdoms-present-surface)
target_link_libraries(oa-kingdoms-present-blit PRIVATE oa-options)
target_compile_features(oa-kingdoms-present-blit PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-blit-test tests/draw.cpp)
  target_link_libraries(
    oa-kingdoms-present-blit-test PRIVATE oa-kingdoms-present-blit oa-test-support oa-options
  )
  add_test(NAME kingdoms-present-blit COMMAND oa-kingdoms-present-blit-test)
endif()
