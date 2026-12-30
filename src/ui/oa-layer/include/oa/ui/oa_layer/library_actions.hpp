// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a press in the Library does in every game: GET, GET WITH, UPDATE and
// UPDATE ALL with their questions, and USE on a key layout with its Undo. A
// game queues the downloads and shows the questions, through the hooks.
#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/library/screen.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace oa::ui::oa_layer {

struct KeyEditorHost;
struct LibraryHost;

/// What a game does for the actions the Library shares.
struct LibraryHooks {
    void* context{}; ///< what the callbacks are called with

    /// Shows a question or a notice over the Library. `answered` is given the
    /// button pressed and tells whether the question closes; without it every
    /// button closes it. Null shows nothing.
    void (*ask)(
        void* context, oa::ui::kit::Question asked, std::function<bool(int32_t button)> answered
    ){};

    /// Queues a package's download. False when it could not start, with the
    /// reason in `why`, which may be empty. Null leaves GET and UPDATE undone.
    bool (*queue)(
        void* context,
        const oa::ui::library::EntryId& entry,
        oa::app::content::DownloadReason reason,
        std::string& why
    ){};

    /// Tells the player why a download could not start. `asked` is true while
    /// the question that led to it still shows; returning true then keeps it
    /// open. Null tells nothing.
    bool (*not_queued)(void* context, std::string_view why, bool asked){};

    /// Returns a notice when an entry's update cannot start now. Null or an
    /// empty result starts it.
    std::optional<oa::ui::kit::Question> (*update_refusal)(
        void* context, const oa::ui::library::Entry& entry
    ){};

    /// Runs once an entry's update is queued. Null does nothing.
    void (*update_queued)(void* context, const oa::ui::library::Entry& entry){};

    /// Returns what USE changes a key layout through. Null leaves USE undone.
    KeyEditorHost (*keys)(void* context){};

    /// UPDATE on the update question goes back from the details page to the list.
    bool update_leaves_details{};
};

/// Asks a question over the Library and goes on when its main button is
/// pressed. Any other button leaves things as they are.
///
/// @param hooks the game's hooks
/// @param asked the question
/// @param go what the main button does
void ask_first(const LibraryHooks& hooks, oa::ui::kit::Question asked, std::function<void()> go);

/// Carries out GET, GET WITH, UPDATE, UPDATE ALL or USE on a key layout.
///
/// GET WITH asks, then queues what the package needs before the package, up
/// to the first one that cannot start. UPDATE asks first where
/// library::update_question says so. UPDATE ALL starts the updates that ask
/// nothing and asks once about the others.
///
/// @param host the Library's host, whose hooks it uses
/// @param result what the input asked for
/// @return false for any other action, and for a download without a queue
bool act_on_library(LibraryHost& host, const oa::ui::library::ScreenResult& result);

} // namespace oa::ui::oa_layer
