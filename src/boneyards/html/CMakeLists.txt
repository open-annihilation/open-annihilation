# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

file(GLOB oa_boneyards_html_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
add_library(oa-boneyards-html ${oa_boneyards_html_sources})
add_library(oa::boneyards::html ALIAS oa-boneyards-html)
target_include_directories(oa-boneyards-html PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(oa-boneyards-html PUBLIC oa-present oa-formats-fnt
  PRIVATE oa-base-text oa-formats-png oa-formats-jpeg oa-platform-text-font oa-options)
if(TARGET Freetype::Freetype)
  target_link_libraries(oa-boneyards-html PRIVATE Freetype::Freetype)
endif()
target_compile_features(oa-boneyards-html PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-html-font-service-test tests/font_service_test.cpp)
  add_test(NAME boneyards-html-font-service COMMAND oa-boneyards-html-font-service-test)
  add_executable(oa-boneyards-html-markup-test tests/markup_test.cpp)
  add_test(NAME boneyards-html-markup COMMAND oa-boneyards-html-markup-test)
  add_executable(oa-boneyards-html-routines-test tests/routines_test.cpp)
  add_test(NAME boneyards-html-routines COMMAND oa-boneyards-html-routines-test)
  foreach(test_id IN ITEMS font-service markup routines)
    target_link_libraries(oa-boneyards-html-${test_id}-test
      PRIVATE oa-boneyards-html oa-formats-png oa-formats-jpeg oa-test-support ZLIB::ZLIB oa-options)
    set_tests_properties(boneyards-html-${test_id} PROPERTIES TIMEOUT 120)
  endforeach()
endif()

# The markup text service over the platform's bundled fonts.
if(TARGET oa-boneyards-platform-fonts)
  add_library(oa-boneyards-html-host-fonts host/src/host_fonts.cpp)
  add_library(oa::boneyards::html_host_fonts ALIAS oa-boneyards-html-host-fonts)
  target_include_directories(oa-boneyards-html-host-fonts PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/host/include")
  target_link_libraries(oa-boneyards-html-host-fonts
    PUBLIC oa-boneyards-html PRIVATE oa-boneyards-platform-fonts oa-options)
  # The extension installs the service for the pages at start-up.
  if(BUILD_TESTING)
    add_executable(oa-boneyards-html-host-fonts-test host/tests/host_fonts_test.cpp)
    target_link_libraries(oa-boneyards-html-host-fonts-test
      PRIVATE oa-boneyards-html-host-fonts oa-boneyards-platform-fonts oa-test-support oa-options)
    target_compile_definitions(oa-boneyards-html-host-fonts-test PRIVATE
      OA_FONTS_DIR="${OA_FONTS_DIR}"
      OA_TEXT_FONTS_DIR="${OA_TEXT_FONTS_DIR}")
    add_test(NAME boneyards-html-host-fonts COMMAND oa-boneyards-html-host-fonts-test)
    set_tests_properties(boneyards-html-host-fonts PROPERTIES TIMEOUT 120)
  endif()
endif()
