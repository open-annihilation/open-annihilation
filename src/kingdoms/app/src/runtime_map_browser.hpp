// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' host for the shared map browser: the offers the screen asks the
// running catalogues for. The screen itself stays in the runtime.
#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/pictures.hpp"
#include "oa/app/content/service.hpp"
#include "oa/ui/oa_layer.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

struct Runtime;

/// What the map browser asks of the catalogues, when they are open.
///
/// A null function is treated as catalogues that are not open. The browser
/// still lists installed maps.
struct MapBrowserOffers {
    void* context{}; ///< passed back to each function
    /// Tells whether the catalogues are open.
    bool (*running)(void* context){};
    /// The catalogues' current lists. Empty when they are not open.
    std::shared_ptr<const oa::app::content::Snapshot> (*snapshot)(void* context){};
    /// The download queue. Empty when the catalogues are not open.
    std::vector<oa::app::content::DownloadView> (*downloads)(void* context){};
    /// Queues one package. Writes why it was refused when `why` is set.
    bool (*queue)(
        void* context, std::string_view registry, std::string_view key, std::string* why
    ){};
    /// The Library's picture cache. Null when the catalogues have no worker.
    oa::app::content::PictureCache* pictures{};
};

/// The map browser, over the room that is open.
///
/// @param runtime the run
/// @param layer the screens it is pushed on
/// @param offers the catalogues, when they are open
/// @return the screen
[[nodiscard]] std::unique_ptr<oa::ui::oa_layer::LayerScreen>
make_map_browser(Runtime& runtime, oa::ui::oa_layer::OaLayer& layer, MapBrowserOffers offers);

} // namespace oa::kingdoms::app
