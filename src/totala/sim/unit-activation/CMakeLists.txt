# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-unit-activation src/activation.cpp PUBLIC oa-options oa-core-types)
if(BUILD_TESTING)
  oa_add_module_test(unit-activation tests/activation_test.cpp PRIVATE oa-sim-unit-activation)
endif()
