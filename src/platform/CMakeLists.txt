# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Host services: token locks, clock, threads, heap, performance counters,
# file/log streams, files' times, the log folder, the machine the game runs on and the
# system's memory.
oa_add_module_library(oa-platform-shims src/allocator.cpp src/crash.cpp src/dataless.cpp
  src/files.cpp src/file_clone.cpp src/file_copy.cpp src/file_time.cpp src/lock.cpp
  src/log_files.cpp src/machine.cpp src/memory_status.cpp src/perf.cpp src/system.cpp
  src/system_memory.cpp
  PUBLIC oa-base-threads oa-options)
if(WIN32)
  target_link_libraries(oa-platform-shims PRIVATE psapi)
endif()
# The system's trash (trash.hpp). macOS uses the file manager. Windows asks
# the shell only to recycle, with no question, back to XP (and a failure on
# Windows 9x). Linux uses the freedesktop.org trash, and iOS and Android
# delete the file because they have no trash.
if(WIN32)
  target_sources(oa-platform-shims PRIVATE src/trash_windows.cpp)
  target_link_libraries(oa-platform-shims PRIVATE shell32 ole32 uuid)
elseif(APPLE AND CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  enable_language(OBJCXX)
  target_sources(oa-platform-shims PRIVATE src/trash_mac.mm)
elseif(ANDROID OR (APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin"))
  target_sources(oa-platform-shims PRIVATE src/trash_remove.cpp)
else()
  target_sources(oa-platform-shims PRIVATE src/trash_xdg.cpp)
endif()
# Files iCloud has moved off the Mac (dataless.hpp): macOS only. iOS and
# every other system build the part that reports none and fetches nothing.
if(APPLE AND CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  enable_language(OBJCXX)
  target_sources(oa-platform-shims PRIVATE src/dataless_mac.mm)
  target_compile_definitions(oa-platform-shims PRIVATE OA_MACOS_DATALESS_FILES=1)
  set_target_properties(oa-platform-shims PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON)
  target_link_libraries(oa-platform-shims PRIVATE "-framework Foundation")
endif()

if(BUILD_TESTING)
  oa_add_module_test(platform-shims tests/platform_test.cpp
    PRIVATE oa-platform-shims oa-test-support)
  # Replacing a file by a temporary file beside it: a new file, a replaced
  # file, one that another program has open for a moment and for good, a name
  # outside ASCII, and a folder left untouched when the replace is refused.
  oa_add_module_test(platform-replace-file tests/replace_file_test.cpp
    PRIVATE oa-platform-shims oa-test-support)
  set_tests_properties(platform-replace-file PROPERTIES TIMEOUT 30)
  # Copying a file's bytes into a new file, as a move across volumes does: the
  # bytes and a readable file come through, a taken name is kept or replaced as
  # asked, and a copy that fails leaves no file.
  oa_add_module_test(platform-file-copy tests/file_copy_test.cpp
    PRIVATE oa-platform-shims oa-test-support)
  set_tests_properties(platform-file-copy PROPERTIES TIMEOUT 30)
  # A file's time as seconds since 1970 and back: known times, one before 1970 rounded down
  # and a round trip, through a clock with to_sys and one of the Visual C++ shape (100 ns
  # ticks from 1601, no to_sys), then through this system's own file clock and a file.
  oa_add_module_test(platform-file-time tests/file_time_test.cpp
    PRIVATE oa-platform-shims oa-test-support)
  set_tests_properties(platform-file-time PROPERTIES TIMEOUT 30)
  # A path's UTF-8 spelling and the path a spelling names: UTF-16 and UTF-8
  # both ways, text that is not UTF-8, and a folder whose names no one code
  # page holds, listed, opened and replaced.
  oa_add_module_test(platform-path-text tests/path_text_test.cpp
    PRIVATE oa-platform-shims oa-test-support oa-platform-preferences)
  set_tests_properties(platform-path-text PROPERTIES TIMEOUT 30)
  oa_add_module_test(platform-log-files tests/log_files_test.cpp
    PRIVATE oa-platform-shims oa-test-support)
  oa_add_module_test(platform-machine tests/machine_test.cpp
    PRIVATE oa-platform-shims oa-test-support)
  # This system's memory sampled as the memory guard samples it: the figures
  # printed, checked for sense, and skipped where the system reports none.
  oa_add_module_test(platform-system-memory tests/system_memory_test.cpp
    PRIVATE oa-platform-shims oa-test-support)
  set_tests_properties(platform-system-memory PROPERTIES SKIP_RETURN_CODE 77)
  # A file in a scratch folder moved to the trash, and gone from the folder.
  # Skips where the system cannot hold the case.
  oa_add_module_test(platform-trash tests/trash_test.cpp PRIVATE oa-platform-shims oa-test-support)
  set_tests_properties(platform-trash PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)
  set_tests_properties(platform-shims PROPERTIES TIMEOUT 60)
  if(OA_SANITIZERS)
    # The crash tests end a child with SIGFPE on purpose; the sanitizer must
    # leave that signal to the program. Leaks are not checked yet. The options
    # are appended to any the caller set, and win over them.
    set_tests_properties(platform-shims PROPERTIES
      ENVIRONMENT_MODIFICATION "ASAN_OPTIONS=string_append::detect_leaks=0:handle_sigfpe=0")
  endif()
endif()

