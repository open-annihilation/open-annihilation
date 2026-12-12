# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms network records bound to the layout of this game. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-netgame-records-port src/records_port.cpp)
add_library(oa::kingdoms::netgame::records_port ALIAS oa-kingdoms-netgame-records-port)
target_include_directories(oa-kingdoms-netgame-records-port PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-records-port PRIVATE oa-options)
target_compile_features(oa-kingdoms-netgame-records-port PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-records-port-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-port-test PRIVATE oa-kingdoms-netgame-records-port oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-port COMMAND oa-kingdoms-netgame-records-port-test)
endif()
