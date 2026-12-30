# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Saved-game bank and SQSH block codec. The caller supplies the on-disk
# record layout; this module compiles none of either game's records.
add_library(oa-data-save-bank
  src/bank.cpp
  src/bank_file.cpp
  src/replace.cpp
  src/squash.cpp)
add_library(oa::data::save_bank ALIAS oa-data-save-bank)
target_include_directories(oa-data-save-bank PUBLIC include)
target_compile_features(oa-data-save-bank PUBLIC cxx_std_20)
target_link_libraries(oa-data-save-bank PRIVATE
  oa-base-bytes
  oa-base-text
  oa-platform-shims
  oa-formats-sqsh
  ZLIB::ZLIB
  oa-options)

if(BUILD_TESTING)
  add_executable(oa-save-bank-record-shape-test tests/record_shape_test.cpp)
  target_link_libraries(oa-save-bank-record-shape-test PRIVATE oa-data-save-bank oa-test-support)
  add_test(NAME save-bank-record-shape COMMAND oa-save-bank-record-shape-test)

  add_executable(oa-save-bank-overwrite-test tests/overwrite_test.cpp)
  target_link_libraries(oa-save-bank-overwrite-test PRIVATE
    oa-data-save-bank oa-platform-shims oa-test-support)
  add_test(NAME save-bank-overwrite COMMAND oa-save-bank-overwrite-test)
endif()
