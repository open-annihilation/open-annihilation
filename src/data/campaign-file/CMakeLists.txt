# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-data-campaign-file INTERFACE)
add_library(oa::data::campaign_file ALIAS oa-data-campaign-file)
target_include_directories(oa-data-campaign-file INTERFACE include)
target_compile_features(oa-data-campaign-file INTERFACE cxx_std_20)
target_link_libraries(oa-data-campaign-file INTERFACE oa-base-text oa-formats-tdf oa-options)

if(BUILD_TESTING)
  add_executable(oa-data-campaign-file-test tests/record_shape_test.cpp)
  target_link_libraries(oa-data-campaign-file-test PRIVATE oa-data-campaign-file oa-test-support)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Observe the briefing allocation and release of the old document.
    target_link_options(oa-data-campaign-file-test PRIVATE "LINKER:--wrap=malloc" "LINKER:--wrap=free")
    target_compile_options(oa-data-campaign-file-test PRIVATE -fno-builtin-malloc -fno-builtin-free)
    target_compile_definitions(oa-data-campaign-file-test PRIVATE OA_CHECK_CAMPAIGN_STORAGE)
  endif()
  add_test(NAME data-campaign-file COMMAND oa-data-campaign-file-test)
endif()
