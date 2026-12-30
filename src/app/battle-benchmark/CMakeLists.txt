# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-app-battle-benchmark src/battle_benchmark.cpp PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(app-battle-benchmark tests/battle_benchmark_test.cpp
    PRIVATE oa-app-battle-benchmark oa-options)
  set_tests_properties(app-battle-benchmark PROPERTIES TIMEOUT 30)
endif()
