# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The functions that Windows XP lacks and the C++ run-time library calls:
# slim locks, condition variables and one-time initialisation on every
# system (where they are tested), and with MinGW the definitions under the
# names programs import them by, which cmake/OaWindowsXp.cmake links into
# every executable of an OA_WINDOWS_XP build.
oa_add_module_library(oa-platform-xp-runtime src/slim_sync.cpp PRIVATE oa-base-threads oa-options)
if(MINGW)
  target_sources(oa-platform-xp-runtime PRIVATE src/windows_functions.cpp)
  target_link_libraries(oa-platform-xp-runtime PRIVATE psapi)
endif()

if(BUILD_TESTING)
  oa_add_module_test(platform-xp-runtime tests/xp_runtime_test.cpp
    PRIVATE oa-platform-xp-runtime oa-base-threads)
  set_tests_properties(platform-xp-runtime PROPERTIES TIMEOUT 60)
endif()
