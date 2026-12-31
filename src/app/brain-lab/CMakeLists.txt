# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Brain Lab (README.md): a match's setup and setup file, when it ends and the
# lines a headless one prints; the setup's window and its map's preview; a
# windowed match's streams, its unit inspector's rows, its editor's files and
# buffers, and the panels that show them. It holds no game's types: each game
# reads its own match and hands the lab what it shows.
oa_add_module_library(oa-app-brain-lab src/brain_lab.cpp src/setup.cpp src/streams.cpp
  src/inspector.cpp src/panels.cpp src/editor.cpp src/editor_view.cpp
  PUBLIC oa-ui-kit
  PRIVATE oa-ui-map-previews oa-formats-oabrain oa-formats-oascript oa-data-brain-library
    oa-data-script-host oa-platform-shims oa-options)

if(BUILD_TESTING)
  # A setup's seats and file, the setup's window and its map's start
  # positions, the tick its match ends on, the report's lines, a windowed
  # match's streams, its panels' layout and the unit inspector's rows.
  oa_add_module_test(app-brain-lab tests/brain_lab_test.cpp tests/brain_record_result_test.cpp
    PRIVATE oa-app-brain-lab oa-test-support oa-options)
  set_tests_properties(app-brain-lab PROPERTIES TIMEOUT 30)
endif()
