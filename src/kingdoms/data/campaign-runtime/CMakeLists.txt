# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Campaign books and Iron Plague availability.
oa_add_module_library(oa-kingdoms-data-campaign-runtime src/campaign_runtime.cpp
  src/progress.cpp
  PUBLIC oa-kingdoms-core-ui
  PRIVATE oa-options oa-kingdoms-data-tdf oa-formats-hpi)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-campaign-runtime-instance tests/campaign_runtime_test.cpp
    PRIVATE oa-kingdoms-data-campaign-runtime oa-test-support oa-options)
  oa_add_module_test(kingdoms-data-campaign-runtime-progress tests/progress_test.cpp
    PRIVATE oa-kingdoms-data-campaign-runtime oa-test-support oa-options)
endif()
