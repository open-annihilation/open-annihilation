# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Turns a decoder's error into an exception for the screens and the
# application.
oa_add_module_library(oa-ui-decoded src/decoded.cpp PUBLIC oa-base-bytes PRIVATE oa-options)
if(BUILD_TESTING)
  oa_add_module_test(ui-decoded tests/decoded_test.cpp PRIVATE oa-ui-decoded oa-options)
endif()
