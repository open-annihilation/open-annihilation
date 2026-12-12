# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms campaign data: missions and the order they are offered. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-campaign src/campaign.cpp)
add_library(oa::kingdoms::data::campaign ALIAS oa-kingdoms-data-campaign)
target_include_directories(oa-kingdoms-data-campaign PUBLIC include)
target_link_libraries(oa-kingdoms-data-campaign PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-campaign PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-campaign-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-campaign-test PRIVATE oa-kingdoms-data-campaign oa-test-support oa-options)
  add_test(NAME kingdoms-data-campaign COMMAND oa-kingdoms-data-campaign-test)
endif()
