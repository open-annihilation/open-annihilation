# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The one reader of supportedGames and requiredExpansions.
add_library(oa-formats-content-needs src/content_needs.cpp)
add_library(oa::formats::content_needs ALIAS oa-formats-content-needs)
target_include_directories(oa-formats-content-needs PUBLIC include)
target_compile_features(oa-formats-content-needs PUBLIC cxx_std_20)
target_link_libraries(oa-formats-content-needs PUBLIC oa-formats-oamod PRIVATE oa-options)
