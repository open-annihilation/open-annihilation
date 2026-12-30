# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Engine services: clock and interval timers, typed per-user preferences,
# token lines and named commands, input queues, the software cursor,
# outlined labels, numbered file names and the SQSH chunk writer, over
# base/geometry.
oa_add_module_library(oa-ui-services src/commands.cpp src/cursor.cpp src/input.cpp src/label.cpp
  src/numbered_file.cpp src/prefs.cpp src/sqsh_writer.cpp src/timers.cpp
  PUBLIC oa-base-geometry oa-platform-preferences oa-platform-shims oa-present-surface oa-options
  PRIVATE oa-base-text oa-base-bytes oa-base-game-loop oa-formats-sqsh oa-formats-hpi ZLIB::ZLIB)

if(BUILD_TESTING)
  oa_add_module_test(engine-services tests/services_test.cpp
    PRIVATE oa-ui-services oa-formats-sqsh oa-base-bytes ZLIB::ZLIB)
  set_tests_properties(engine-services PROPERTIES TIMEOUT 60)

  # The SQSH chunk writer's bytes, pinned for every platform.
  oa_add_module_test(sqsh-writer-golden tests/sqsh_writer_golden_test.cpp
    PRIVATE oa-ui-services oa-formats-hpi oa-options)
endif()
