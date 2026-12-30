# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The keyframes a replay keeps, and which of them a jump restores. Both games
# store their own saved moments and share this reel.
oa_add_module_library(oa-session-keyframes src/reel.cpp)
