# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The values a Windows laptop's graphics drivers read from the game's
# executable to start it on the discrete graphics card. The drivers read the
# executable's own export table, so the game links the object itself, as an
# object library: a static library's object that nothing calls would be left
# out of the link.
if(WIN32)
  # The name is a variable so a listing of this file skips a library built only on Windows.
  set(oa_platform_graphics_preference oa-platform-graphics-preference)
  add_library(${oa_platform_graphics_preference} OBJECT src/graphics_preference.cpp)
  add_library(oa::platform::graphics_preference ALIAS oa-platform-graphics-preference)
  target_compile_features(oa-platform-graphics-preference PUBLIC cxx_std_20)
  target_link_libraries(oa-platform-graphics-preference PRIVATE oa-options)
endif()

# The graphics card Windows' own graphics settings start the game on, which
# the Graphics card setting writes for the executable: the value's text on
# every system, so that it is tested everywhere, and the registry on Windows.
oa_add_module_library(oa-platform-graphics-preference-user src/user_gpu_preference.cpp
  PRIVATE oa-options)
if(WIN32)
  target_sources(oa-platform-graphics-preference-user PRIVATE src/user_gpu_preference_windows.cpp)
  target_link_libraries(oa-platform-graphics-preference-user PRIVATE advapi32)
endif()

if(BUILD_TESTING)
  # The value's text with each choice applied, Windows' own fields kept.
  oa_add_module_test(platform-graphics-preference-user tests/user_gpu_preference_test.cpp
    PRIVATE oa-platform-graphics-preference-user oa-test-support oa-options)
endif()
