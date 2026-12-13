# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Layered pictures for Kingdoms menu backgrounds and icons. The text is TDF,
# read by oa-formats-tdf.
add_library(oa-formats-tsf src/tsf.cpp)
add_library(oa::formats::tsf ALIAS oa-formats-tsf)
target_include_directories(oa-formats-tsf PUBLIC include)
target_link_libraries(oa-formats-tsf PRIVATE oa-options oa-formats-tdf)
target_compile_features(oa-formats-tsf PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-tsf-test tests/tsf_test.cpp)
  target_link_libraries(oa-formats-tsf-test PRIVATE oa-formats-tsf oa-options)
  add_test(NAME formats-tsf COMMAND oa-formats-tsf-test)

  if(COMMAND oa_add_kingdoms_game_data_test)
    add_executable(oa-kingdoms-tsf-sweep-test tests/sweep_test.cpp)
    target_link_libraries(oa-kingdoms-tsf-sweep-test PRIVATE oa-formats-tsf oa-formats-hpi
      oa-test-game-data oa-options)
    oa_add_kingdoms_game_data_test(kingdoms-tsf-sweep-data oa-kingdoms-tsf-sweep-test)
  endif()
endif()
