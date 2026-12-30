# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms network records. Header-only: net.h is the layout, and it compiles
# as C11 and as C++20.
enable_language(C)

add_library(oa-kingdoms-core-net INTERFACE)
add_library(oa::kingdoms::core::net ALIAS oa-kingdoms-core-net)
target_include_directories(oa-kingdoms-core-net INTERFACE include)
target_link_libraries(oa-kingdoms-core-net INTERFACE oa-kingdoms-core-game)
target_compile_features(oa-kingdoms-core-net INTERFACE cxx_std_20)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-core-net-c tests/records_test.c
    PRIVATE oa-kingdoms-core-net oa-core-types oa-options)
  set_target_properties(oa-kingdoms-core-net-c-test PROPERTIES
    C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)

  oa_add_module_test(kingdoms-core-net-cpp tests/records_test.cpp
    PRIVATE oa-kingdoms-core-net oa-core-types oa-options)
endif()
