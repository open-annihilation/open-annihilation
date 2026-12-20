# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms digests of the script, model, feature and menu files a match plays.
add_library(oa-kingdoms-data-content-digest src/content_digest.cpp)
add_library(oa::kingdoms::data::content_digest ALIAS oa-kingdoms-data-content-digest)
target_include_directories(oa-kingdoms-data-content-digest PUBLIC include)
target_link_libraries(oa-kingdoms-data-content-digest PUBLIC oa::formats::hpi)
target_link_libraries(oa-kingdoms-data-content-digest PRIVATE oa-options oa-base-sha256 oa-data-mutators)
target_compile_features(oa-kingdoms-data-content-digest PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-content-digest-test tests/content_digest_test.cpp)
  target_link_libraries(oa-kingdoms-data-content-digest-test
    PRIVATE oa-kingdoms-data-content-digest oa-base-sha256 oa-formats-hpi oa-test-support oa-options)
  add_test(NAME kingdoms-data-content-digest COMMAND oa-kingdoms-data-content-digest-test)
endif()
