# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-build-site INTERFACE)
add_library(oa::sim::build_site ALIAS oa-sim-build-site)
target_include_directories(oa-sim-build-site INTERFACE include)
target_compile_features(oa-sim-build-site INTERFACE cxx_std_20)
target_link_libraries(oa-sim-build-site INTERFACE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(sim-build-site tests/build_site_test.cpp
    PRIVATE oa-sim-build-site oa-test-support)
endif()
