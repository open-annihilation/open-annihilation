# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A small fixed pool of worker threads that runs a job's bands with the
# calling thread, on the platform layer's threads and wake events.
oa_add_module_library(oa-platform-job-pool src/job_pool.cpp
  PUBLIC oa-platform-shims
  PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(platform-job-pool tests/job_pool_test.cpp
    PRIVATE oa-platform-job-pool oa-options)
  set_tests_properties(platform-job-pool PROPERTIES TIMEOUT 60)
endif()
