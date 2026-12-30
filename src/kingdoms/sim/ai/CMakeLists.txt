# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms computer players. Seat knowledge, squad records, orders and profile scripts.
oa_add_module_library(oa-kingdoms-sim-ai src/profile.cpp src/knowledge.cpp src/squads.cpp
  PUBLIC
    oa::kingdoms::core::game
    oa::kingdoms::core::combat
    oa::kingdoms::core::ui
    oa::kingdoms::data::tdf
    oa::kingdoms::sim::core
    oa::kingdoms::sim::map
    oa::kingdoms::sim::movement
    oa::kingdoms::sim::orders
  PRIVATE
    oa::base::game_math
    oa-base-rand15
    oa::sim::ai_shared
    oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-ai tests/profile_test.cpp tests/knowledge_test.cpp
    tests/squads_test.cpp
    PRIVATE oa-kingdoms-sim-ai oa::sim::ai_shared oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-ai-step tests/step_test.cpp
    PRIVATE oa-kingdoms-sim-ai oa-test-support oa-options)
endif()
