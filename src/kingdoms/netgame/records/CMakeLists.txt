# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Records a Kingdoms network game sends and receives. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-netgame-records src/records.cpp)
add_library(oa::kingdoms::netgame::records ALIAS oa-kingdoms-netgame-records)
target_include_directories(oa-kingdoms-netgame-records PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-records PRIVATE oa-options)
target_compile_features(oa-kingdoms-netgame-records PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-records-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-test PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records COMMAND oa-kingdoms-netgame-records-test)
endif()
