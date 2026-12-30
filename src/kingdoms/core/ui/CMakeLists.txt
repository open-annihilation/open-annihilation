# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms interface and renderer records. Header-only: ui.h is the layout,
# and it compiles as C11 and as C++20.
enable_language(C)

add_library(oa-kingdoms-core-ui INTERFACE)
add_library(oa::kingdoms::core::ui ALIAS oa-kingdoms-core-ui)
target_include_directories(oa-kingdoms-core-ui INTERFACE include)
target_compile_features(oa-kingdoms-core-ui INTERFACE cxx_std_20)
target_link_libraries(oa-kingdoms-core-ui INTERFACE oa-base-layout)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-core-ui-c tests/records_test.c
    PRIVATE oa-kingdoms-core-ui oa-kingdoms-core-game oa-core-types oa-options)
  set_target_properties(oa-kingdoms-core-ui-c-test PROPERTIES
    C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)

  oa_add_module_test(kingdoms-core-ui-cpp tests/records_test.cpp
    PRIVATE oa-kingdoms-core-ui oa-kingdoms-core-game oa-core-types oa-options)
endif()
