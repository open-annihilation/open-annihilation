# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A Kingdoms frame on its way to the window: a picture drawn
# into the frame, and the colours of the frame's samples.
oa_add_module_library(oa-kingdoms-present-output src/output.cpp
  PUBLIC oa-kingdoms-present-surface oa-kingdoms-present-core oa-present-output
  PRIVATE oa-present-drawing oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-present-output tests/output_test.cpp
    PRIVATE oa-kingdoms-present-output oa-test-support oa-options)
endif()
