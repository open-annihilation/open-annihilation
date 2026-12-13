# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# JPEG pictures for Kingdoms terrain and the pictures of units and weapons.
# The decoder is IJG libjpeg 6b from third_party/libjpeg. The stdio source is
# not compiled. The encoder sources are compiled into the test only, so the
# library that draws pictures does not link them. Warnings are off for those
# files only: a later -Wall turns -w back on, so oa-options is not linked and
# the portable floating-point settings are applied here. Symbols are hidden so
# a system copy of the same entry points cannot take their place.

set(oa_jpeg_dir "${PROJECT_SOURCE_DIR}/third_party/libjpeg")
set(oa_jpeg_sources
  ${oa_jpeg_dir}/jdapimin.c
  ${oa_jpeg_dir}/jdapistd.c
  ${oa_jpeg_dir}/jdcoefct.c
  ${oa_jpeg_dir}/jdcolor.c
  ${oa_jpeg_dir}/jddctmgr.c
  ${oa_jpeg_dir}/jdhuff.c
  ${oa_jpeg_dir}/jdinput.c
  ${oa_jpeg_dir}/jdmainct.c
  ${oa_jpeg_dir}/jdmarker.c
  ${oa_jpeg_dir}/jdmaster.c
  ${oa_jpeg_dir}/jdmerge.c
  ${oa_jpeg_dir}/jdphuff.c
  ${oa_jpeg_dir}/jdpostct.c
  ${oa_jpeg_dir}/jdsample.c
  ${oa_jpeg_dir}/jdtrans.c
  ${oa_jpeg_dir}/jidctflt.c
  ${oa_jpeg_dir}/jidctfst.c
  ${oa_jpeg_dir}/jidctint.c
  ${oa_jpeg_dir}/jidctred.c
  ${oa_jpeg_dir}/jquant1.c
  ${oa_jpeg_dir}/jquant2.c
  ${oa_jpeg_dir}/jcomapi.c
  ${oa_jpeg_dir}/jerror.c
  ${oa_jpeg_dir}/jutils.c
  ${oa_jpeg_dir}/jmemmgr.c
  ${oa_jpeg_dir}/jmemnobs.c)

add_library(oa-formats-jpeg-ijg STATIC ${oa_jpeg_sources})
add_library(oa::formats::jpeg_ijg ALIAS oa-formats-jpeg-ijg)
target_include_directories(oa-formats-jpeg-ijg SYSTEM PRIVATE ${oa_jpeg_dir})
if(MSVC)
  target_compile_options(oa-formats-jpeg-ijg PRIVATE /W0 /fp:strict)
else()
  target_compile_options(oa-formats-jpeg-ijg PRIVATE
    -w -fno-fast-math -ffp-contract=off -fvisibility=hidden)
endif()

add_library(oa-formats-jpeg src/jpeg.cpp)
add_library(oa::formats::jpeg ALIAS oa-formats-jpeg)
target_include_directories(oa-formats-jpeg PUBLIC include)
target_include_directories(oa-formats-jpeg SYSTEM PRIVATE ${oa_jpeg_dir})
target_compile_features(oa-formats-jpeg PUBLIC cxx_std_20)
target_link_libraries(oa-formats-jpeg PRIVATE oa-options oa-formats-jpeg-ijg)

if(BUILD_TESTING)
  # Encoder objects for the unit test's progressive picture. The shared files
  # already live in oa-formats-jpeg-ijg and are not compiled again.
  set(oa_jpeg_encoder_sources
    ${oa_jpeg_dir}/jcapimin.c
    ${oa_jpeg_dir}/jcapistd.c
    ${oa_jpeg_dir}/jccoefct.c
    ${oa_jpeg_dir}/jccolor.c
    ${oa_jpeg_dir}/jcdctmgr.c
    ${oa_jpeg_dir}/jchuff.c
    ${oa_jpeg_dir}/jcinit.c
    ${oa_jpeg_dir}/jcmainct.c
    ${oa_jpeg_dir}/jcmarker.c
    ${oa_jpeg_dir}/jcmaster.c
    ${oa_jpeg_dir}/jcparam.c
    ${oa_jpeg_dir}/jcphuff.c
    ${oa_jpeg_dir}/jcprepct.c
    ${oa_jpeg_dir}/jcsample.c
    ${oa_jpeg_dir}/jctrans.c
    ${oa_jpeg_dir}/jfdctflt.c
    ${oa_jpeg_dir}/jfdctfst.c
    ${oa_jpeg_dir}/jfdctint.c)
  add_library(oa-formats-jpeg-encode STATIC ${oa_jpeg_encoder_sources})
  add_library(oa::formats::jpeg_encode ALIAS oa-formats-jpeg-encode)
  target_include_directories(oa-formats-jpeg-encode SYSTEM PRIVATE ${oa_jpeg_dir})
  if(MSVC)
    target_compile_options(oa-formats-jpeg-encode PRIVATE /W0 /fp:strict)
  else()
    target_compile_options(oa-formats-jpeg-encode PRIVATE
      -w -fno-fast-math -ffp-contract=off -fvisibility=hidden)
  endif()

  add_executable(oa-formats-jpeg-test tests/decode_test.cpp)
  target_include_directories(oa-formats-jpeg-test SYSTEM PRIVATE ${oa_jpeg_dir})
  target_link_libraries(oa-formats-jpeg-test PRIVATE oa-formats-jpeg oa-formats-jpeg-encode
    oa-formats-jpeg-ijg oa-test-support oa-options)
  add_test(NAME formats-jpeg COMMAND oa-formats-jpeg-test)
  set_tests_properties(formats-jpeg PROPERTIES TIMEOUT 60)

  if(COMMAND oa_add_kingdoms_game_data_test)
    add_executable(oa-kingdoms-jpeg-sweep-test tests/sweep_test.cpp)
    target_link_libraries(oa-kingdoms-jpeg-sweep-test PRIVATE oa-formats-jpeg oa-formats-hpi
      oa-base-sha256 oa-test-game-data oa-test-support oa-options)
    oa_add_kingdoms_game_data_test(kingdoms-jpeg-sweep-data oa-kingdoms-jpeg-sweep-test)
    set_tests_properties(kingdoms-jpeg-sweep-data PROPERTIES TIMEOUT 1200)
  endif()
endif()
