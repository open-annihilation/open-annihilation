# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms digests of the script, model, feature and menu files a match plays.
oa_add_module_library(oa-kingdoms-data-content-digest src/content_digest.cpp
  PUBLIC oa::formats::hpi
  PRIVATE oa-options oa-base-sha256 oa-data-mutators)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-content-digest tests/content_digest_test.cpp
    PRIVATE oa-kingdoms-data-content-digest oa-base-sha256 oa-formats-hpi oa-test-support
      oa-options)
endif()
