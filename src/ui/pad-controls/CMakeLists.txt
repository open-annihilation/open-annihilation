# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The gamepad controls' model: the pad in use and what it has, the layers and
# the maps from buttons to actions, the timing pieces, the right trackpad as a
# pointer, the gyro, the stick cursor, haptics and the button glyphs, with no
# SDL, no clock of its own and no app header (pad_controls.hpp,
# docs/controllers.md).
oa_add_module_library(oa-ui-pad-controls src/pad_map.cpp src/pad_pointer.cpp src/stick_cursor.cpp
  src/pad_timing.cpp src/pad_feel.cpp
  PRIVATE oa-options)

if(BUILD_TESTING)
  # Timelines of pad input and what each piece gives, and the maps; the wedge points are
  # checked against the touch radial's own hit test.
  oa_add_module_test(ui-pad-controls tests/pad_controls_test.cpp
    PRIVATE oa-ui-pad-controls oa-ui-touch-hud oa-test-support oa-options)
endif()
