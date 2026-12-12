# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Layered pictures for Kingdoms menu backgrounds and icons. Registered empty; the behaviour is not here yet.
add_library(oa-formats-tsf src/tsf.cpp)
add_library(oa::formats::tsf ALIAS oa-formats-tsf)
target_include_directories(oa-formats-tsf PUBLIC include)
target_link_libraries(oa-formats-tsf PRIVATE oa-options)
target_compile_features(oa-formats-tsf PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-tsf-test tests/module_test.cpp)
  target_link_libraries(oa-formats-tsf-test PRIVATE oa-formats-tsf oa-test-support oa-options)
  add_test(NAME formats-tsf COMMAND oa-formats-tsf-test)
endif()
