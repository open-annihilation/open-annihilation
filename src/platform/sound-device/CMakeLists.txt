# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The system's own sound device for the sound output that mixes in the
# engine: the wave-out device on Windows, none elsewhere.
oa_add_module_library(oa-platform-sound-device src/sound_device.cpp PRIVATE oa-options)
if(WIN32)
  target_link_libraries(oa-platform-sound-device PRIVATE winmm)
endif()
