# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Animated PNG (APNG) writer: palette frames, each stored as the rectangle
# that changed, deflated through zlib.
add_library(oa-formats-apng src/apng.cpp)
add_library(oa::formats::apng ALIAS oa-formats-apng)
target_include_directories(oa-formats-apng PUBLIC include)
target_link_libraries(oa-formats-apng PRIVATE ZLIB::ZLIB oa-options)
target_compile_features(oa-formats-apng PUBLIC cxx_std_20)

if(BUILD_TESTING)
  # The writer's chunks, frames and refusals, read back through zlib and the
  # engine's PNG reader. With --write DIR it also leaves its movies there,
  # which apng-decoders plays through the decoders the machine has.
  add_executable(oa-formats-apng-test tests/apng_test.cpp)
  target_link_libraries(oa-formats-apng-test PRIVATE oa-formats-apng oa-formats-png ZLIB::ZLIB
    oa-test-support oa-options)
  add_test(NAME apng-writer COMMAND oa-formats-apng-test)
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_test(NAME apng-decoders COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_apng_decoders.py"
      --writer $<TARGET_FILE:oa-formats-apng-test>
      --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/apng-decoders")
    set_tests_properties(apng-decoders PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
  endif()
endif()
