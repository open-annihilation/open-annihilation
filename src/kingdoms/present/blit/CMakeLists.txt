# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Copying Kingdoms pictures onto a 16-bit frame.
oa_add_module_library(oa-kingdoms-present-blit src/blit.cpp
  PUBLIC oa-kingdoms-present-surface
  PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-present-blit tests/draw.cpp
    PRIVATE oa-kingdoms-present-blit oa-test-support oa-options)
endif()
