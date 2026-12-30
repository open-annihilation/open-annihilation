# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# 8-bit draw host of the gadget engine: record draws, the whole-panel draw
# and panel face blits.
oa_add_module_library(oa-ui-gadget-render src/gadget_text.cpp src/gadget_types.cpp
  src/panel_draw.cpp
  PUBLIC oa-ui-gui-input oa-ui-gui-layout oa-present
  PRIVATE oa-base-text oa-base-game-math oa-base-threads oa-ui-frontend-renderer oa-present-model
    oa-ui-services oa-data-defs oa-options)

if(BUILD_TESTING)
  oa_add_module_test(gadget-render tests/gadget_render_test.cpp
    PRIVATE oa-ui-gadget-render oa-options)
endif()
