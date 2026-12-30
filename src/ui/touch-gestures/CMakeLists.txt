# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The touch controls' gesture recogniser: finger reports in, taps, holds,
# drags, pans, pinches and two-finger taps out, with no SDL and no clock of
# its own (touch_gestures.hpp).
oa_add_module_library(oa-ui-touch-gestures src/touch_gestures.cpp PRIVATE oa-options)

if(BUILD_TESTING)
  # Timelines of finger reports and the gestures each gives.
  oa_add_module_test(ui-touch-gestures tests/touch_gestures_test.cpp
    PRIVATE oa-ui-touch-gestures oa-test-support oa-options)
endif()
