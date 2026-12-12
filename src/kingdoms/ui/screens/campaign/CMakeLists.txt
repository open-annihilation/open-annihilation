# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms campaign, briefing and loading screens. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-screens-campaign src/campaign.cpp)
add_library(oa::kingdoms::ui::screens_campaign ALIAS oa-kingdoms-ui-screens-campaign)
target_include_directories(oa-kingdoms-ui-screens-campaign PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-campaign PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-screens-campaign PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-campaign-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-campaign-test PRIVATE oa-kingdoms-ui-screens-campaign oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-campaign COMMAND oa-kingdoms-ui-screens-campaign-test)
endif()
