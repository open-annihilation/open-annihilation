# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The match-state digest reads a whole match, so it builds on the match
# runtime, which itself links oa-sim-trace for its trace stream.
oa_add_module_library(oa-sim-state-hash src/state_hash.cpp
  PUBLIC oa-sim-trace oa-sim-match-runtime oa-base-game-loop oa-sim-world-environment
  PRIVATE oa-data-persist oa-sim-script-state oa-options)
