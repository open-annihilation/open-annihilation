// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library's Add registry and Add mirror window.
#pragma once

#include "oa/app/content/service.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/oa_layer.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::oa_layer {

/// What the registry window uses until it closes.
struct RegistryHost {
    OaLayer& layer;
    oa::app::content::Service& service;
    std::function<void()> changed; ///< refreshes the Library after an addition
    uint64_t* checks{};            ///< counts requests when present
    /// A game with a picture cache supplies both callbacks.
    std::function<void(std::string_view, std::string_view)> ask_picture{};
    std::function<std::optional<library::Badge>(std::string_view, std::string_view)> picture{};
};

/// Opens the window on an address, or empty for the player to type one.
///
/// @param host the layer, content service and callbacks for this window
/// @param address the address to check at once, if any
void open_add_registry(RegistryHost host, std::optional<std::string> address = {});

/// Opens the window for a mirror of an added registry.
///
/// @param host the layer, content service and callbacks for this window
/// @param registry_id the registry whose keys the mirror must match
void open_add_mirror(RegistryHost host, std::string_view registry_id);

/// Opens the window on a descriptor the player opened.
///
/// @param host the layer, content service and callbacks for this window
/// @param name the descriptor's file name
/// @param bytes the file's contents when read
/// @param why the reason reading failed
void open_registry_file(
    RegistryHost host,
    std::string name,
    std::optional<std::vector<uint8_t>> bytes,
    std::string_view why
);

} // namespace oa::ui::oa_layer
