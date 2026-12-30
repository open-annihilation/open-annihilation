# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A setup's last set, the crash record, and the questions both games ask.
oa_add_module_library(oa-app-mutators-memory src/mutators_memory.cpp src/questions.cpp
  PUBLIC oa-platform-preferences oa-data-mutators oa-ui-mutator-picker oa-ui-kit
  PRIVATE oa-ui-library oa-formats-oamut oa-options)
