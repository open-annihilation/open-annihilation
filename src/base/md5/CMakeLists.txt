# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# MD5 (RFC 1321), with which the engine checks a digest a format or a login
# stores.
add_library(oa-base-md5 src/md5.cpp)
add_library(oa::base::md5 ALIAS oa-base-md5)
target_include_directories(oa-base-md5 PUBLIC include)
target_compile_features(oa-base-md5 PUBLIC cxx_std_20)
target_link_libraries(oa-base-md5 PUBLIC oa-options)
# A cabinet file is tens of megabytes; without optimisation a Debug build
# spends seconds hashing one. The Microsoft compiler's Debug run-time checks
# do not allow the same flag.
if(NOT MSVC)
  target_compile_options(oa-base-md5 PRIVATE $<$<CONFIG:Debug>:-O2>)
endif()

if(BUILD_TESTING)
  add_executable(oa-base-md5-test tests/md5_test.cpp)
  target_link_libraries(oa-base-md5-test PRIVATE oa-base-md5)
  add_test(NAME base-md5 COMMAND oa-base-md5-test)
endif()
