# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The bytes the renderers copy to the graphics card and read back from it.
add_library(oa-base-card-copies INTERFACE)
add_library(oa::base::card_copies ALIAS oa-base-card-copies)
target_include_directories(oa-base-card-copies INTERFACE include)
target_compile_features(oa-base-card-copies INTERFACE cxx_std_20)
