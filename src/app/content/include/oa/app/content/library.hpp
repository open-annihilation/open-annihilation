// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/ui/library/library.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <optional>

namespace oa::app::content {

/// Returns where a queued download stands, as the Library's queue line says it.
///
/// @param state the queue's state
/// @return the phase, absent for a cancelled download
[[nodiscard]] std::optional<ui::library::QueueItem::Phase> phase_of(DownloadState state) noexcept;

/// Adds the catalogue listings and the expansion chooser's entries in order.
///
/// @param[in,out] inputs the Library's lists
/// @param snapshot the catalogue for this game
/// @param describe fills a listing's details and pictures, never called for
///     an expansion, installer or missing package
void append_library_listings(
    ui::library::Inputs& inputs,
    const Snapshot& snapshot,
    const std::function<void(ui::library::Listing&, const Entry&)>& describe
);

/// Adds a download to the Library's queue, leaving out demos and cancelled downloads.
///
/// @param[in,out] inputs the Library's lists
/// @param queued the download
/// @param snapshot the catalogues to look up the version in, null when unavailable
/// @param[in,out] finished_scans first installed-data reading for each completed download
/// @param look_up the Library's words, null for English
void append_library_download(
    ui::library::Inputs& inputs,
    const DownloadView& queued,
    const Snapshot* snapshot,
    std::map<uint64_t, uint64_t>& finished_scans,
    LookUp look_up
);

} // namespace oa::app::content
