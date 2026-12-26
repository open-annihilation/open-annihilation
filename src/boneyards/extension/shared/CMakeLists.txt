# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-boneyards-extension-shared STATIC boneyards_data.cpp)
add_library(oa::boneyards::extension_shared ALIAS oa-boneyards-extension-shared)
target_include_directories(oa-boneyards-extension-shared PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(oa-boneyards-extension-shared PUBLIC oa-data-mod-profile
  PRIVATE oa-data-languages oa-options)
target_compile_features(oa-boneyards-extension-shared PUBLIC cxx_std_20)
