# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Cross-compile for 64-bit ARM Windows with a mingw-w64 cross-compiler from
# macOS or Linux. The compiler is aarch64-w64-mingw32-g++ (a mingw-w64 gcc,
# or the same name from an llvm-mingw toolchain).
#
#   cmake -S . -B build-windows-arm64 \
#     -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/aarch64-w64-mingw32.cmake
#
# tools/build_windows.sh --arch arm populates the dependencies and names
# this file. mingw-w64-common.cmake beside this file does the rest.

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR ARM64)

set(oa_mingw_triple aarch64-w64-mingw32)
set(oa_mingw_name windows-arm64)
set(oa_mingw_target_flags "")
set(oa_mingw_flags_if_accepted "")
include("${CMAKE_CURRENT_LIST_DIR}/mingw-w64-common.cmake")
