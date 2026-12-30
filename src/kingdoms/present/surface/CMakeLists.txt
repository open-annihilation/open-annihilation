# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The 16-bit picture a Kingdoms frame is drawn into.
oa_add_module_library(oa-kingdoms-present-surface src/surface.cpp PRIVATE oa-options)
# The battle that draws this frame also turns the live camera.
target_link_libraries(oa-kingdoms-present-surface PUBLIC oa-kingdoms-present-live)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-present-surface tests/frame.cpp
    PRIVATE oa-kingdoms-present-surface oa-kingdoms-core-ui oa-test-support oa-options)
endif()
