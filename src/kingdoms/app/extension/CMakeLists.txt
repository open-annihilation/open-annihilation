# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The table's code is compiled into oa-kingdoms-app. An extension links this
# target for the header (oa/kingdoms/app/extension.hpp) and does not link
# oa-kingdoms-app: the game links both, and linking the app from here would
# be a cycle. The headers come through oa-kingdoms-app-headers.
add_library(oa-kingdoms-app-extension INTERFACE)
add_library(oa::kingdoms::app::extension ALIAS oa-kingdoms-app-extension)
target_link_libraries(oa-kingdoms-app-extension INTERFACE oa-kingdoms-app-headers)
target_compile_features(oa-kingdoms-app-extension INTERFACE cxx_std_20)
