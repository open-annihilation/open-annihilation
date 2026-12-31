# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-transport-groups STATIC src/transport_groups.cpp)
add_library(oa::sim::transport_groups ALIAS oa-sim-transport-groups)
target_include_directories(oa-sim-transport-groups PUBLIC include)
target_compile_features(oa-sim-transport-groups PUBLIC cxx_std_20)
target_link_libraries(oa-sim-transport-groups PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(sim-transport-groups tests/transport_groups_test.cpp
    PRIVATE oa-sim-transport-groups oa-test-support)
endif()
