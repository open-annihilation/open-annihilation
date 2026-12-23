# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The battle seen from above as the graphics card draws it, for every game:
# the card's executor, the battle's target and the ground's pages, over the
# shared card scene. A build without the platform layer has no card
# (src/battle_card_none.cpp).
if(OA_BUILD_PLATFORM)
  add_library(oa-app-battle-card src/battle_card.cpp)
  target_link_libraries(oa-app-battle-card PRIVATE oa-app-card oa-app-card-executor
    oa-app-shell-card-picture oa-app-shell-render-host oa-app-shell-render-policy
    oa-base-float-precision oa-present-card-scene oa-present-gpu-world oa-present-scene
    oa-ui-engine-settings SDL3::SDL3)
else()
  add_library(oa-app-battle-card src/battle_card_none.cpp)
endif()
add_library(oa::app::battle_card ALIAS oa-app-battle-card)
target_include_directories(oa-app-battle-card PUBLIC include)
target_compile_features(oa-app-battle-card PUBLIC cxx_std_20)
target_link_libraries(oa-app-battle-card PRIVATE oa-options)

if(BUILD_TESTING AND OA_BUILD_PLATFORM)
  # A turned picture that stays on the card, drawn from there, after a new
  # size and on another renderer, and read back where it must be.
  add_executable(oa-app-battle-card-test tests/battle_card_test.cpp)
  target_link_libraries(oa-app-battle-card-test PRIVATE oa-app-battle-card oa-app-shell-render-host
    oa-app-render-pattern oa-test-support oa-options SDL3::SDL3)
  add_test(NAME app-battle-card COMMAND oa-app-battle-card-test)
endif()
