# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Campaign books and Iron Plague availability.
add_library(oa-kingdoms-data-campaign-runtime
  src/campaign_runtime.cpp
  src/campaign-01.cpp
  src/campaign-02.cpp)
add_library(oa::kingdoms::data::campaign_runtime ALIAS oa-kingdoms-data-campaign-runtime)
target_include_directories(oa-kingdoms-data-campaign-runtime PUBLIC include)
target_link_libraries(oa-kingdoms-data-campaign-runtime PUBLIC oa-kingdoms-core-ui PRIVATE oa-options oa-kingdoms-data-tdf oa-formats-hpi)
target_compile_features(oa-kingdoms-data-campaign-runtime PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-campaign-runtime-test tests/campaign_runtime_test.cpp)
  target_link_libraries(oa-kingdoms-data-campaign-runtime-test
    PRIVATE oa-kingdoms-data-campaign-runtime oa-test-support oa-options)
  add_test(NAME kingdoms-data-campaign-runtime COMMAND oa-kingdoms-data-campaign-runtime-test)

  add_executable(oa-kingdoms-data-campaign-runtime-instance-test tests/campaign-01_test.cpp)
  target_link_libraries(oa-kingdoms-data-campaign-runtime-instance-test
    PRIVATE oa-kingdoms-data-campaign-runtime oa-test-support oa-options)
  add_test(NAME kingdoms-data-campaign-runtime-instance
    COMMAND oa-kingdoms-data-campaign-runtime-instance-test)

  add_executable(oa-kingdoms-data-campaign-runtime-progress-test tests/campaign-02_test.cpp)
  target_link_libraries(oa-kingdoms-data-campaign-runtime-progress-test
    PRIVATE oa-kingdoms-data-campaign-runtime oa-test-support oa-options)
  add_test(NAME kingdoms-data-campaign-runtime-progress
    COMMAND oa-kingdoms-data-campaign-runtime-progress-test)
endif()
