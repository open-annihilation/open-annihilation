// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The fingerprint is computed at build time. It names the one package whose
// brain draws the match's own random stream.

#include "classic_kingdoms.hpp"

#include "classic_kingdoms_fingerprint.hpp"

#include "oa/sim/brains/classic.hpp"

#include <vector>

namespace oa::kingdoms::app {

const oa::app::ShippedBrain& shipped_classic_kingdoms() noexcept {
    static constexpr oa::app::ShippedBrain brain{
        .id = "classic-kingdoms",
        .name = "Classic Kingdoms",
        .unreadable = "the brain package could not be read",
        .is_this_builds = [](const oa::app::InstalledBrain& installed) {
            std::vector<oa::sim::brains::PackageFile> files;
            files.reserve(installed.files.size());
            for (const auto& [path, bytes] : installed.files)
                files.push_back({path, bytes});
            const auto print = oa::sim::brains::classic_fingerprint(files);
            return print[0] != '\0' && classic_kingdoms_print() == print.data();
        },
    };
    return brain;
}

std::string_view classic_kingdoms_print() noexcept {
    return oa::sim::brains::classic_kingdoms_fingerprint;
}

} // namespace oa::kingdoms::app
