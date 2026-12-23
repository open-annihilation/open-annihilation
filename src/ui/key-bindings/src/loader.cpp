// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Chooses the layout for a run and the player's own changes on it, from what
// the caller read (loader.hpp).

#include "oa/ui/key_bindings/loader.hpp"

#include "oa/ui/key_bindings/layout_file.hpp"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::ui::key_bindings {
namespace {

namespace oakeys = oa::formats::oakeys;
namespace library = oa::data::key_library;

/// Takes a manifest as the chosen layout.
///
/// @param manifest the manifest
/// @param[in,out] loaded receives the layout, its base, its id and its helpers
/// @return false when the layout cannot be used, and `loaded` is unchanged
///         but for its log
bool choose(const oakeys::Manifest& manifest, LoadedKeys& loaded) {
    Layout layout;
    if (!usable_layout(manifest, layout, loaded.log))
        return false;
    loaded.base = layout.base;
    loaded.base_id = layout.id.empty() ? std::string(builtin_layout_id) : layout.id;
    loaded.chosen = std::move(layout);
    if (manifest.helpers.toggle)
        loaded.toggle = *manifest.helpers.toggle;
    loaded.hold_to_confirm = manifest.helpers.hold_to_confirm;
    return true;
}

/// Refuses the layout the command line named.
///
/// @param asked the name as written
/// @param why the reason
/// @param log the lines logged so far
/// @return a load that holds the refusal, logged
LoadedKeys refused(const std::string& asked, std::string_view why, std::vector<std::string> log) {
    LoadedKeys loaded;
    loaded.refusal = "--keys: " + asked + ": " + std::string(why);
    loaded.log = std::move(log);
    loaded.log.push_back(loaded.refusal);
    return loaded;
}

} // namespace

bool safe_layout_id(std::string_view id) noexcept {
    if (id.empty() || id == "." || id == ".." || id.starts_with("own-"))
        return false;
    return id.find_first_of("/\\:") == std::string_view::npos;
}

bool usable_layout(
    const oakeys::Manifest& manifest, Layout& layout, std::vector<std::string>& log
) {
    std::vector<LayoutProblem> problems;
    const bool parsed = layout_from_manifest(manifest, nullptr, layout, problems);
    bool blocked = false;
    for (const LayoutProblem& problem : problems) {
        log.push_back(
            "oakeys.yaml:" + std::to_string(problem.line) + ":" + std::to_string(problem.column) +
            ": " + problem.key + ": " + problem.message
        );
        blocked = blocked || !problem.warning;
    }
    return parsed && !blocked;
}

LoadedKeys load_key_bindings(const LoadInput& input) {
    static const library::Listing no_listing;
    const library::Listing& listing = input.listing != nullptr ? *input.listing : no_listing;
    const bool one_run = input.reset || !input.asked.empty();

    LoadedKeys loaded;
    if (input.reset) {
        // The built-in layout.
    } else if (!input.asked.empty()) {
        const oakeys::Manifest* manifest = input.opened;
        if (manifest == nullptr && input.asked != builtin_layout_id) {
            const library::Installed* installed = library::find(listing, input.asked);
            if (installed == nullptr)
                return refused(input.asked, "it is not installed", {});
            manifest = &installed->manifest;
        }
        if (manifest != nullptr && !choose(*manifest, loaded))
            return refused(input.asked, "the layout cannot be read", std::move(loaded.log));
    } else {
        std::string asked;
        if (!input.preferred_for_mod.empty() && input.preferred_for_mod != "same")
            asked = input.preferred_for_mod;
        if (asked.empty())
            asked = input.preferred;
        if (!asked.empty() && asked != builtin_layout_id && asked != "same") {
            const library::Installed* installed = library::find(listing, asked);
            if (installed == nullptr)
                loaded.log.push_back("layout " + asked + " is not installed; using oa-default");
            else if (!choose(installed->manifest, loaded))
                loaded.log.push_back(
                    "layout " + installed->manifest.id + " cannot be read; using oa-default"
                );
        }
    }

    loaded.own_applies = !one_run;
    if (!loaded.own_applies)
        return loaded;
    // The player's own changes sit in a folder named for the layout they
    // change. One the listing left out names itself in the problems.
    const std::string own_folder = library::own_folder_name(loaded.base_id);
    for (const library::Installed& installed : listing.layouts) {
        if (installed.folder.filename() != own_folder)
            continue;
        loaded.own_manifest = installed.manifest;
        Layout own;
        if (usable_layout(installed.manifest, own, loaded.log))
            loaded.own = std::move(own);
        else
            loaded.own_broken = true;
        break;
    }
    if (!loaded.own_manifest) {
        const std::string left_out = own_folder + ": ";
        for (const std::string& problem : listing.problems) {
            if (!problem.starts_with(left_out))
                continue;
            loaded.own_broken = true;
            loaded.log.push_back(problem);
        }
    }
    if (loaded.own_manifest && !loaded.own_broken) {
        if (loaded.own_manifest->helpers.toggle)
            loaded.toggle = *loaded.own_manifest->helpers.toggle;
        if (loaded.own_manifest->helpers.hold_to_confirm)
            loaded.hold_to_confirm = loaded.own_manifest->helpers.hold_to_confirm;
    }
    return loaded;
}

} // namespace oa::ui::key_bindings
