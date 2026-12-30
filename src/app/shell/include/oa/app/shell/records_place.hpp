// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where a start keeps its renderer records: what the shell tells a game's
// start, and what the renderer host opens its records with.
#pragma once

#include <filesystem>
#include <string>

namespace oa::app {

/// Where a start keeps the renderer records.
struct RecordsPlace {
    /// The folder of the player's own preferences file, which holds both
    /// files of the records; empty keeps the records and the sentinel in
    /// memory for the run, as with a named --preferences-file.
    std::filesystem::path folder{};
    /// The running engine's build: its version and the commit it was built
    /// from, which strikes, records and remembered rungs are written under,
    /// so that those of another build are dropped as the file is read.
    std::string engine_build{};
};

} // namespace oa::app
