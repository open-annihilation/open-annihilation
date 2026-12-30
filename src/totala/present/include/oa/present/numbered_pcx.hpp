// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The game's numbered screenshots and film frames: PCX files counted on from
// the highest number already in a directory.

#include "oa/present/display.hpp"
#include "oa/present/pcx.hpp"

namespace oa::present {

// Directory boundary of the numbered writer: the find-first/next walk over a
// wildcard path and the file the picture goes to.
struct NumberedFileHost {
    void* context = nullptr;
    // Calls `visit` with each name (no directory part) matching `pattern`.
    void (*list)(
        void* context, const char* pattern, void (*visit)(void* user, const char* name), void* user
    ) = nullptr;
    // Opens `path` for writing; false when it cannot be created.
    bool (*open)(void* context, const char* path, ByteStream* stream) = nullptr;
};

/// Writes the display's active surface as the PCX numbered one past the highest already there.
///
/// Existing <directory><prefix>*.pcx names are listed and the new file is
/// <directory><prefix>NNNN.pcx, with a backslash added after a directory that
/// lacks one, kept whole however long the directory is. The stream is closed
/// afterwards.
///
/// @param display display whose active surface and palette are saved
/// @param directory target directory; may be empty
/// @param prefix file name prefix
/// @param host directory listing and file creation boundary
/// @return false while the display draws to its back buffer, when there is
///     no memory to spell the file's path, when the file cannot be opened or
///     the write fails
/// @quirk The number is read with atoi right after the prefix, so names whose
///     digits do not follow the prefix count as 0.
bool save_numbered_pcx(
    const DisplayContext& display,
    const char* directory,
    const char* prefix,
    const NumberedFileHost& host
) noexcept;

} // namespace oa::present
