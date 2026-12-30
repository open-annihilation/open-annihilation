# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The settings in effect for TA: Kingdoms (settings.hpp) and its profile.
# The pages it adds are src/kingdoms/ui/settings. The OA layer hosts the dialog.
oa_add_module_library(oa-ui-settings src/settings.cpp src/profile.cpp
  PUBLIC oa-ui-kit oa-platform-preferences oa-ui-engine-settings oa-ui-game-switch
  PRIVATE oa-platform-shims oa-data-languages oa-options)
