# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-app-command-line src/command_line.cpp)
# command_line.hpp names the shell switch handler. Link the shell's interface
# target, which publishes that header, instead of naming its include directory.
target_link_libraries(oa-app-command-line PUBLIC oa-app-shell-includes PRIVATE oa-options)
if(BUILD_TESTING)
  oa_add_module_test(command-line tests/command_line_test.cpp
    PRIVATE oa-app-command-line oa-options)
endif()
