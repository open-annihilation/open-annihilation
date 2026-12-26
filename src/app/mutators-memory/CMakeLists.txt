# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A setup's last set, the crash record, and the questions both games ask.
add_library(oa-app-mutators-memory src/mutators_memory.cpp src/questions.cpp)
add_library(oa::app::mutators_memory ALIAS oa-app-mutators-memory)
target_include_directories(oa-app-mutators-memory PUBLIC include)
target_compile_features(oa-app-mutators-memory PUBLIC cxx_std_20)
target_link_libraries(oa-app-mutators-memory PUBLIC oa-platform-preferences
  oa-data-mutators oa-ui-mutator-picker oa-ui-kit PRIVATE oa-ui-library
  oa-formats-oamut oa-options)
