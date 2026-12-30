# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Player markers drawn while shape cues are in effect. Both games link it.
add_library(oa-present-shape-marks src/shape_marks.cpp)
add_library(oa::present::shape_marks ALIAS oa-present-shape-marks)
target_include_directories(oa-present-shape-marks PUBLIC include)
target_compile_features(oa-present-shape-marks PUBLIC cxx_std_20)
