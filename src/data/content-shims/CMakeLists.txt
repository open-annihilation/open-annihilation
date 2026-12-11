# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Compatibility shims: corrections to exact files of published mods whose
# data cannot work as written (docs/mods/compatibility-shims.md).
add_library(oa-data-content-shims src/content_shims.cpp)
add_library(oa::data::content_shims ALIAS oa-data-content-shims)
target_include_directories(oa-data-content-shims PUBLIC include)
target_compile_features(oa-data-content-shims PUBLIC cxx_std_20)
target_link_libraries(oa-data-content-shims PUBLIC oa-base-sha256 oa-options)
if(BUILD_TESTING)
  add_executable(oa-data-content-shims-test tests/content_shims_test.cpp)
  target_link_libraries(oa-data-content-shims-test PRIVATE oa-data-content-shims oa-test-support)
  add_test(NAME data-content-shims COMMAND oa-data-content-shims-test)
endif()
