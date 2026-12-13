# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The table's code is compiled into oa-kingdoms-app. An extension links this
# target for the header (oa/kingdoms/app/extension.hpp) and does not link
# oa-kingdoms-app: the game links both, and linking the app from here would
# be a cycle. The include directories are that target's, read when the
# extension is compiled, which is after oa-kingdoms-app exists.
add_library(oa-kingdoms-app-extension INTERFACE)
add_library(oa::kingdoms::app::extension ALIAS oa-kingdoms-app-extension)
target_include_directories(oa-kingdoms-app-extension INTERFACE
  $<TARGET_PROPERTY:oa-kingdoms-app,INTERFACE_INCLUDE_DIRECTORIES>)
target_compile_features(oa-kingdoms-app-extension INTERFACE cxx_std_20)
