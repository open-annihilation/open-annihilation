# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

if(BUILD_TESTING)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  add_executable(oa-kingdoms-installed-content-test installed_content_test.cpp)
  target_link_libraries(oa-kingdoms-installed-content-test PRIVATE
    oa-test-support oa-test-game-data oa-options oa-audio oa-formats-hpi oa-formats-objects3d
    oa-formats-tnt oa-formats-ota oa-formats-crt oa-formats-cob oa-formats-gaf oa-formats-fnt
    oa-formats-gui oa-formats-tdf oa-formats-tsf oa-formats-jpeg oa-formats-palette-sets oa-formats-png oa-formats-zip)

  # Run the readers that need a whole set of files in the same data test.
  set(readers oa-hpi-kingdoms-test oa-formats-palette-sets-kingdoms-test oa-font-kingdoms-test
    oa-kingdoms-data-defs-misc-install-test oa-kingdoms-data-defs-ai-install-test
    oa-kingdoms-data-campaign-install-test oa-kingdoms-data-languages-installed-test
    oa-kingdoms-bink-sweep-test)
  set(commands)
  foreach(reader IN LISTS readers)
    list(APPEND commands -- "$<TARGET_FILE:${reader}>")
  endforeach()
  foreach(kind sides movement units features canbuild sounds effects)
    set(reader oa-kingdoms-data-defs-${kind}-test)
    list(APPEND readers ${reader})
    list(APPEND commands -- "$<TARGET_FILE:${reader}>" --data)
  endforeach()
  list(APPEND readers oa-audio-music-decoder-test oa-audio-wave-chunks-test)
  add_dependencies(oa-kingdoms-installed-content-test ${readers})
  set(sweep_name kingdoms-installed-content-data)
  oa_add_kingdoms_game_data_test(${sweep_name} ${Python3_EXECUTABLE}
    "${CMAKE_CURRENT_SOURCE_DIR}/installed_content.py" "$<TARGET_FILE:oa-kingdoms-installed-content-test>"
    ${commands} -- "$<TARGET_FILE:oa-audio-music-decoder-test>" --kingdoms
    -- "$<TARGET_FILE:oa-audio-wave-chunks-test>" --kingdoms)
  set_tests_properties(${sweep_name} PROPERTIES TIMEOUT 2400 COST 100)
endif()
