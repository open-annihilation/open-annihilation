# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The 16-bit picture a Kingdoms frame is drawn into.
add_library(oa-kingdoms-present-surface src/surface.cpp)
add_library(oa::kingdoms::present::surface ALIAS oa-kingdoms-present-surface)
target_include_directories(oa-kingdoms-present-surface PUBLIC include)
target_link_libraries(oa-kingdoms-present-surface PRIVATE oa-options)
target_compile_features(oa-kingdoms-present-surface PUBLIC cxx_std_20)
# The battle that draws this frame also turns the live camera.
target_link_libraries(oa-kingdoms-present-surface PUBLIC oa-kingdoms-present-live)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-surface-test tests/frame.cpp)
  target_link_libraries(
    oa-kingdoms-present-surface-test PRIVATE oa-kingdoms-present-surface oa-kingdoms-core-ui oa-test-support oa-options
  )
  add_test(NAME kingdoms-present-surface COMMAND oa-kingdoms-present-surface-test)
endif()
