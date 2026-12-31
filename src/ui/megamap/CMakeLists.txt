# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The picture side of ui.megamap: no game's records.
oa_add_module_library(oa-ui-megamap src/megamap.cpp PUBLIC oa-platform-job-pool)

if(BUILD_TESTING)
  oa_add_module_test(ui-megamap tests/megamap_test.cpp PRIVATE oa-ui-megamap oa-test-support)
endif()
