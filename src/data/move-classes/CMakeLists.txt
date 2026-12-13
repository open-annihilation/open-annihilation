# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Movement-class limits read the same way by both games.
add_library(oa-data-move-classes INTERFACE)
add_library(oa::data::move_classes ALIAS oa-data-move-classes)
target_include_directories(oa-data-move-classes INTERFACE include)
target_compile_features(oa-data-move-classes INTERFACE cxx_std_20)
target_link_libraries(oa-data-move-classes INTERFACE oa-formats-tdf)
