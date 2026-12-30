# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-present-card-model src/card_model.cpp
  PUBLIC oa-present-gpu-world oa-sim-model-runtime
  PRIVATE oa-options)
