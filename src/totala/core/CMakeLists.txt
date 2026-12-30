# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

enable_language(C)
add_library(oa-core-types INTERFACE)
add_library(oa::core::types ALIAS oa-core-types)
target_include_directories(oa-core-types INTERFACE include)
target_compile_features(oa-core-types INTERFACE cxx_std_20)
target_link_libraries(oa-core-types INTERFACE oa-base-layout)
if(BUILD_TESTING)
  oa_add_module_test(core-types-c tests/core_types_test.c PRIVATE oa-core-types oa-options)
  set_target_properties(oa-core-types-c-test PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
  oa_add_module_test(core-types-cpp tests/core_types_test.cpp PRIVATE oa-core-types oa-options)
  oa_add_module_test(core-world-c tests/world_test.c PRIVATE oa-core-types oa-options)
  set_target_properties(oa-core-world-c-test PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
  oa_add_module_test(core-world-cpp tests/world_test.cpp PRIVATE oa-core-types oa-options)
endif()
