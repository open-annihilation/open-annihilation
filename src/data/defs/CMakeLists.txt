# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-data-defs-layout src/layout.cpp)
add_library(oa::data::defs_layout ALIAS oa-data-defs-layout)
target_include_directories(oa-data-defs-layout PUBLIC include)
target_compile_features(oa-data-defs-layout PUBLIC cxx_std_20)
target_link_libraries(oa-data-defs-layout PRIVATE oa-options)
