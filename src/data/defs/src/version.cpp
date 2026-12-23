// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/defs/version.hpp"
#include "oa/data/defs/layout.hpp"

#include "oa/formats/tdf.hpp"

namespace oa::data::defs {

bool revision_gpf_mismatch(const Files* files, const char* variant) noexcept {
    char path[path_capacity];
    build_variant_path(
        files, path, sizeof path, directory_name(DataDirectory::gamedata), "version", "tdf", variant
    );
    formats::tdf::OwnedDocument document;
    bool mismatch = false;
    if (load_tdf_file(files, path, document.get(), nullptr)) {
        char version[0x40];
        mismatch =
            !formats::tdf::select_section(document.get(), "Version") ||
            !formats::tdf::get_string(
                formats::tdf::cursor(document.get()), "GPFVersion", version, sizeof version, ""
            ) ||
            formats::tdf::compare_nocase(expected_gpf_version, version) != 0;
    }
    return mismatch;
}

} // namespace oa::data::defs
