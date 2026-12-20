# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The dot-commands players type as chat. Both games' battle rooms read them here.
add_library(oa-netgame-recorder-commands src/recorder_commands.cpp)
add_library(oa::netgame::recorder_commands ALIAS oa-netgame-recorder-commands)
target_include_directories(oa-netgame-recorder-commands PUBLIC include)
target_compile_features(oa-netgame-recorder-commands PUBLIC cxx_std_20)
target_link_libraries(oa-netgame-recorder-commands PRIVATE oa-base-text oa-options)

if(BUILD_TESTING)
  add_executable(oa-netgame-recorder-commands-test tests/recorder_commands_test.cpp)
  target_link_libraries(oa-netgame-recorder-commands-test PRIVATE oa-netgame-recorder-commands oa-test-support)
  add_test(NAME net-recorder-commands COMMAND oa-netgame-recorder-commands-test)
  set_tests_properties(net-recorder-commands PROPERTIES TIMEOUT 30)
endif()
