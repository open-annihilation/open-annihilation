# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-kingdoms-present-model
  include/oa/kingdoms/present/model.hpp
  include/oa/kingdoms/present/model/geometry.hpp
  include/oa/kingdoms/present/model/faces.hpp
  include/oa/kingdoms/present/model/pieces.hpp
  src/render-model-01.cpp
  src/render-model-05.cpp
  src/render-model-06.cpp)
add_library(oa::kingdoms::present::model ALIAS oa-kingdoms-present-model)
target_include_directories(oa-kingdoms-present-model PUBLIC include)
target_link_libraries(oa-kingdoms-present-model
  PUBLIC oa-kingdoms-core-combat oa-kingdoms-core-unit oa-base-bytes oa-kingdoms-data-defs-units
         oa-kingdoms-present-core oa-sim-sprite-animation
  PRIVATE oa-formats-objects3d oa-base-game-math oa-kingdoms-core-game oa-options)
target_compile_features(oa-kingdoms-present-model PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-model-test tests/model_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-test
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-present-model COMMAND oa-kingdoms-present-model-test)

  add_executable(oa-kingdoms-present-model-01-test tests/render-model-01_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-01-test
    PRIVATE oa-kingdoms-present-model oa-formats-objects3d oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-01 COMMAND oa-kingdoms-present-model-01-test)

  add_executable(oa-kingdoms-present-model-05-test tests/render-model-05_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-05-test
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-05 COMMAND oa-kingdoms-present-model-05-test)

  add_executable(oa-kingdoms-present-model-06-test tests/render-model-06_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-06-test
    PRIVATE oa-kingdoms-present-model oa-formats-objects3d oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-06 COMMAND oa-kingdoms-present-model-06-test)
endif()
