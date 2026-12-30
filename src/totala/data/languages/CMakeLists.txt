# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The names and descriptions players see for unit types.
oa_add_module_library(oa-data-languages-unit-texts src/unit_texts.cpp
  PUBLIC oa-core-types oa-data-defs oa-data-languages
  PRIVATE oa-options)
