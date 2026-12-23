# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-base-fnv1a INTERFACE)
add_library(oa::base::fnv1a ALIAS oa-base-fnv1a)
target_include_directories(oa-base-fnv1a INTERFACE include)
target_compile_features(oa-base-fnv1a INTERFACE cxx_std_20)
