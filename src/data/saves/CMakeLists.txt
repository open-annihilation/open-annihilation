# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The content a save, a recording or a film notes, what loading one that needs
# other content asks, and the file a save's name is kept in.
add_library(oa-data-saves src/content_record.cpp src/save_mod.cpp src/save_mutators.cpp
  src/save_name.cpp src/save_profile.cpp)
add_library(oa::data::saves ALIAS oa-data-saves)
target_include_directories(oa-data-saves PUBLIC include)
target_compile_features(oa-data-saves PUBLIC cxx_std_20)
target_link_libraries(oa-data-saves PUBLIC oa-data-content-bundles oa-data-save-bank
  PRIVATE oa-base-text oa-platform-shims)

if(BUILD_TESTING)
  add_executable(oa-data-saves-test tests/content_record_test.cpp)
  target_link_libraries(oa-data-saves-test PRIVATE oa-data-saves oa-test-support)
  add_test(NAME data-saves COMMAND oa-data-saves-test)
  add_executable(oa-data-saves-name-test tests/save_name_test.cpp)
  target_link_libraries(oa-data-saves-name-test PRIVATE oa-data-saves oa-test-support)
  add_test(NAME data-saves-name COMMAND oa-data-saves-name-test)
endif()
