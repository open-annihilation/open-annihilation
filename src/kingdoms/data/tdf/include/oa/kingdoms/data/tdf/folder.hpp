// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"

#include <string>
#include <stdint.h>

namespace oa::kingdoms::data::tdf {

enum class FileResult { missing_or_empty, failed, loaded };

/// Reads a gamedata folder's TDF files in the store's listing order.
///
/// @param store installed game assets
/// @param folder directory name below gamedata
/// @param read accepts nonempty text and its byte count and returns whether it loaded
/// @param result receives each file's path and outcome before the next file
void walk_folder(const AssetStore& store, const std::string& folder, auto read, auto result) {
    const auto directory = "gamedata/" + folder + "/";
    for (const auto& entry : store.find("gamedata\\" + folder + "\\*.tdf")) {
        if (entry.directory)
            continue;
        const auto path = directory + entry.name;
        const auto file = store.read_if_present(path);
        if (!file || file->bytes.empty()) {
            result(path.c_str(), FileResult::missing_or_empty);
            continue;
        }
        const auto& bytes = file->bytes;
        const bool loaded =
            bytes.size() <= formats::tdf::max_input_bytes &&
            read(reinterpret_cast<const char*>(bytes.data()), static_cast<uint32_t>(bytes.size()));
        result(path.c_str(), loaded ? FileResult::loaded : FileResult::failed);
    }
}

} // namespace oa::kingdoms::data::tdf
