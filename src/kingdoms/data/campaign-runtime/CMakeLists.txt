# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A Kingdoms campaign while a mission is being played. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-campaign-runtime src/campaign_runtime.cpp)
add_library(oa::kingdoms::data::campaign_runtime ALIAS oa-kingdoms-data-campaign-runtime)
target_include_directories(oa-kingdoms-data-campaign-runtime PUBLIC include)
target_link_libraries(oa-kingdoms-data-campaign-runtime PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-campaign-runtime PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-campaign-runtime-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-campaign-runtime-test PRIVATE oa-kingdoms-data-campaign-runtime oa-test-support oa-options)
  add_test(NAME kingdoms-data-campaign-runtime COMMAND oa-kingdoms-data-campaign-runtime-test)
endif()
