# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# glTF 2.0 binary models. The reader takes a byte span and does not open files.
add_library(oa-formats-gltf src/gltf.cpp)
add_library(oa::formats::gltf ALIAS oa-formats-gltf)
target_include_directories(oa-formats-gltf PUBLIC include)
target_link_libraries(oa-formats-gltf PUBLIC oa-base-bytes PRIVATE oa-formats-json oa-options)
target_compile_features(oa-formats-gltf PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-gltf-test tests/gltf_test.cpp)
  target_link_libraries(oa-formats-gltf-test PRIVATE oa-formats-gltf oa-test-support oa-options)
  add_test(NAME formats-gltf COMMAND oa-formats-gltf-test)
  set_tests_properties(formats-gltf PROPERTIES TIMEOUT 60)
endif()
