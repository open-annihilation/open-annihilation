# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# How a Kingdoms network game carries its records. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-netgame-transport src/transport.cpp)
add_library(oa::kingdoms::netgame::transport ALIAS oa-kingdoms-netgame-transport)
target_include_directories(oa-kingdoms-netgame-transport PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-transport PRIVATE oa-options)
target_compile_features(oa-kingdoms-netgame-transport PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-transport-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-transport-test PRIVATE oa-kingdoms-netgame-transport oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-transport COMMAND oa-kingdoms-netgame-transport-test)
endif()
