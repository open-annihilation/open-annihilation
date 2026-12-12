# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Choosing and walking a Kingdoms campaign. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-campaign src/campaign.cpp)
add_library(oa::kingdoms::ui::campaign ALIAS oa-kingdoms-ui-campaign)
target_include_directories(oa-kingdoms-ui-campaign PUBLIC include)
target_link_libraries(oa-kingdoms-ui-campaign PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-campaign PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-campaign-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-campaign-test PRIVATE oa-kingdoms-ui-campaign oa-test-support oa-options)
  add_test(NAME kingdoms-ui-campaign COMMAND oa-kingdoms-ui-campaign-test)
endif()
