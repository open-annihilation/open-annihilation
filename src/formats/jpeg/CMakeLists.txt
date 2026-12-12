# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# JPEG pictures used for Kingdoms terrain and unit art. Registered empty; the behaviour is not here yet.
add_library(oa-formats-jpeg src/jpeg.cpp)
add_library(oa::formats::jpeg ALIAS oa-formats-jpeg)
target_include_directories(oa-formats-jpeg PUBLIC include)
target_link_libraries(oa-formats-jpeg PRIVATE oa-options)
target_compile_features(oa-formats-jpeg PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-jpeg-test tests/module_test.cpp)
  target_link_libraries(oa-formats-jpeg-test PRIVATE oa-formats-jpeg oa-test-support oa-options)
  add_test(NAME formats-jpeg COMMAND oa-formats-jpeg-test)
endif()
