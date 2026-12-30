# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# OAShaders: a shader and its manifest, read from their folder, checked,
# compiled for Full 3D's graphics interfaces, and the unit shaders' choice
# and inputs.
add_library(oa-present-shader-packs src/shader.cpp src/compile.cpp src/unit_shading.cpp)
add_library(oa::present::shader_packs ALIAS oa-present-shader-packs)
target_include_directories(oa-present-shader-packs PUBLIC include)
target_link_libraries(oa-present-shader-packs PRIVATE oa-formats-oamod oa-formats-content-needs
  oa-formats-oamut oa-platform-shims oa-options)
target_compile_features(oa-present-shader-packs PUBLIC cxx_std_20)

# The compiler: glslang for GLSL to SPIR-V and SPIRV-Cross's C interface for
# SPIR-V to Metal. A build without them refuses every shader, with a line
# in the log, and draws as if none were installed.
set(oa_shader_default AUTO)
if(WIN32)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(oa_shader_default ON)
  else()
    set(oa_shader_default OFF)
  endif()
endif()
set(OA_SHADER_COMPILER "${oa_shader_default}" CACHE STRING
  "Compile graphics packs' shaders: AUTO uses glslang and SPIRV-Cross when found, ON requires them, OFF leaves them out")
set_property(CACHE OA_SHADER_COMPILER PROPERTY STRINGS AUTO ON OFF)
set(oa_shader_compiler_found FALSE)
if(WIN32 AND OA_SHADER_COMPILER STREQUAL "ON")
  # Build the static targets in the same configuration as the engine. This
  # keeps the C++ runtime and the library dependencies correct with both
  # Visual Studio and MinGW. The bootstrap runs on the build host.
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/tools/bootstrap_windows_deps.py"
    "${PROJECT_SOURCE_DIR}/tools/bootstrap_shader_compiler.py")
  execute_process(COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/bootstrap_windows_deps.py"
    --shader-sources "${PROJECT_BINARY_DIR}" COMMAND_ERROR_IS_FATAL ANY)
  add_subdirectory("${PROJECT_BINARY_DIR}/shader-sources" "${PROJECT_BINARY_DIR}/shader-libs" EXCLUDE_FROM_ALL)
  # With this definition SPIRV-Cross writes the time of the configure and
  # the engine's commit into the program.
  get_target_property(oa_spvc_definitions spirv-cross-c COMPILE_DEFINITIONS)
  list(REMOVE_ITEM oa_spvc_definitions HAVE_SPIRV_CROSS_GIT_VERSION)
  set_property(TARGET spirv-cross-c PROPERTY COMPILE_DEFINITIONS "${oa_spvc_definitions}")
  # Give the C headers the same include path as an installed SPIRV-Cross.
  get_target_property(oa_spvc_source spirv-cross-c SOURCE_DIR)
  set(OA_SPIRV_CROSS_C_INCLUDE "${CMAKE_CURRENT_BINARY_DIR}/include")
  foreach(header IN ITEMS spirv_cross_c.h spirv.h)
    configure_file("${oa_spvc_source}/${header}" "${OA_SPIRV_CROSS_C_INCLUDE}/spirv_cross/${header}" COPYONLY)
  endforeach()
  set(oa_spirv_cross_libraries spirv-cross-c)
  set(oa_shader_compiler_found TRUE)
elseif(NOT OA_SHADER_COMPILER STREQUAL "OFF")
  # glslang names the SPIR-V optimiser it was built with; its own package
  # brings the library it needs in turn.
  find_package(SPIRV-Tools-opt CONFIG QUIET)
  find_package(glslang CONFIG QUIET)
  find_path(OA_SPIRV_CROSS_C_INCLUDE spirv_cross/spirv_cross_c.h)
  find_library(OA_SPIRV_CROSS_C_LIBRARY NAMES spirv-cross-c-shared spirv-cross-c)
  set(oa_spirv_cross_libraries "")
  if(OA_SPIRV_CROSS_C_LIBRARY)
    set(oa_spirv_cross_libraries "${OA_SPIRV_CROSS_C_LIBRARY}")
    if(OA_SPIRV_CROSS_C_LIBRARY MATCHES "\\.a$")
      get_filename_component(oa_spvc_dir "${OA_SPIRV_CROSS_C_LIBRARY}" DIRECTORY)
      foreach(oa_spvc_dep IN ITEMS spirv-cross-msl spirv-cross-hlsl spirv-cross-cpp
          spirv-cross-reflect spirv-cross-glsl spirv-cross-core)
        find_library(OA_SPIRV_CROSS_DEP_${oa_spvc_dep} NAMES ${oa_spvc_dep}
          HINTS "${oa_spvc_dir}")
        if(OA_SPIRV_CROSS_DEP_${oa_spvc_dep})
          list(APPEND oa_spirv_cross_libraries "${OA_SPIRV_CROSS_DEP_${oa_spvc_dep}}")
        endif()
      endforeach()
    endif()
  endif()
  if(TARGET glslang::glslang AND TARGET glslang::glslang-default-resource-limits AND
      OA_SPIRV_CROSS_C_INCLUDE AND oa_spirv_cross_libraries)
    set(oa_shader_compiler_found TRUE)
  elseif(OA_SHADER_COMPILER STREQUAL "ON")
    message(FATAL_ERROR "OA_SHADER_COMPILER is ON, but glslang or SPIRV-Cross's C interface was not found")
  endif()
endif()
if(oa_shader_compiler_found)
  target_compile_definitions(oa-present-shader-packs PRIVATE OA_SHADER_COMPILER)
  target_include_directories(oa-present-shader-packs SYSTEM PRIVATE ${OA_SPIRV_CROSS_C_INCLUDE})
  target_link_libraries(oa-present-shader-packs PRIVATE glslang::glslang
    glslang::glslang-default-resource-limits ${oa_spirv_cross_libraries})
  message(STATUS "Graphics packs' shaders: compiled with glslang and SPIRV-Cross")
else()
  message(STATUS "Graphics packs' shaders: this build cannot compile them")
endif()

if(BUILD_TESTING)
  # The manifest, the source checks with the line each refusal names, the
  # input block, the rule for several shaders, and the two reference
  # shaders compiled for both graphics interfaces.
  add_executable(oa-present-shader-packs-test tests/shader_packs_test.cpp)
  target_link_libraries(oa-present-shader-packs-test PRIVATE oa-present-shader-packs
    oa-test-support oa-options)
  target_compile_definitions(oa-present-shader-packs-test PRIVATE
    "OA_EXAMPLE_SHADERS=\"${PROJECT_SOURCE_DIR}/src/formats/graphics-pack/examples/example-units/shaders\""
    "OA_STANDARD_UNIT_STAGE=\"${PROJECT_SOURCE_DIR}/src/totala/app/shaders/live_scene_fragment.glsl\"")
  add_test(NAME present-shader-packs
    COMMAND oa-present-shader-packs-test "${CMAKE_CURRENT_BINARY_DIR}/validated")
  set_tests_properties(present-shader-packs PROPERTIES TIMEOUT 60)
  # Every text the test compiled, checked again by the reference validator
  # (glslangValidator and spirv-val) and the Metal writer; skipped where
  # those tools are not installed.
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_test(NAME present-shader-packs-validate
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/validate_shaders.py
        "${CMAKE_CURRENT_BINARY_DIR}/validated")
    set_tests_properties(present-shader-packs-validate PROPERTIES TIMEOUT 120
      SKIP_RETURN_CODE 77 DEPENDS present-shader-packs)
  endif()
endif()
