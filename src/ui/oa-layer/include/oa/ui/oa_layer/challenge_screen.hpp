// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The check that the player is a person, over whichever menu is open, for
// either game. A registry may ask for it before a download goes on. A game
// hands its download queue and the Library's game rows to a ChallengeWatch
// once a frame; the watch opens one question for the download that waits,
// keeps it up to date, and closes it once the registry has the answer.
#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/ui/engine_settings/challenge.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/oa_layer.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace oa::ui::oa_layer {

/// The downloads a watch reads, and what its window's buttons ask of them.
struct ChallengeQueue {
    /// Returns a count that moves on when items would give something else.
    std::function<uint64_t()> generation{};
    /// Returns the queue.
    std::function<std::vector<oa::app::content::DownloadView>()> items{};
    std::function<void(uint64_t item)> cancel{}; ///< cancels one download
    std::function<void(uint64_t item)> retry{};  ///< starts one download again
    /// Presses a demo's row in the Library: starts its download, or cancels
    /// the one that runs.
    std::function<void(library::GameSlot demo)> press_demo{};
    std::function<void(const std::string& page)> open{}; ///< opens the check's page
    bool can_open{};                                     ///< a page can be opened on this computer
};

/// Follows the downloads for one game and shows their checks.
class ChallengeWatch {
  public:

    /// Shows, refreshes or closes the check. Called once a frame.
    ///
    /// The window opens over any menu, and over a question that only shows a
    /// download's progress. It waits behind a notice, and behind a question
    /// the player has still to answer. Cancel cancels the download and the
    /// same registry's downloads that have not started.
    ///
    /// @param layer the layer the window shows on
    /// @param queue the downloads
    /// @param games the Library's games, whose demos download on their own
    /// @param playing a match runs or loads: nothing shows, nothing is
    ///     cancelled, and the check opens on the next menu
    /// @return the window, when this call opened it
    LayerScreen*
    follow(OaLayer& layer, ChallengeQueue queue, const library::Games& games, bool playing);

  private:

    /// The download the window follows.
    struct Subject {
        const oa::app::content::DownloadView* row{}; ///< null when no check waits
        bool expired{};                              ///< the check ran out
    };

    /// Returns a download's row.
    ///
    /// @param item the download
    /// @return the row; null when none has the number
    [[nodiscard]] const oa::app::content::DownloadView* row_of(uint64_t item) const;

    /// Tells whether Cancel closed a download's check, with its present code.
    ///
    /// @param row the download
    /// @return true when the window stays closed for it
    [[nodiscard]] bool dismissed(const oa::app::content::DownloadView& row) const;

    /// Returns the download the window follows: one whose check waits, else
    /// the one it followed once that check has run out, else the newest that
    /// ran out.
    ///
    /// @return the download, and whether its check ran out
    [[nodiscard]] Subject subject() const;

    /// Cancels the download followed, and the same registry's downloads that
    /// have not started.
    void cancel();

    /// Starts the download followed again, for a new code.
    void retry();

    ChallengeQueue queue_{};                               ///< as follow was last given it
    std::vector<oa::app::content::DownloadView> queued_{}; ///< the queue at generation_
    std::vector<oa::app::content::DownloadView> rows_{};   ///< queued_ and the demos
    uint64_t generation_{};                                ///< the queue's count at queued_
    bool read_{};                                          ///< queued_ has been read
    uint64_t shown_item_{};                                ///< the download followed; 0 for none
    uint64_t dismissed_item_{};                            ///< the one Cancel closed; 0 for none
    std::string dismissed_code_{};                         ///< the code Cancel closed
    oa::ui::engine_settings::ChallengeWindow shown_{};     ///< what the window shows
    std::string page_{};                                   ///< the page its button opens
};

} // namespace oa::ui::oa_layer
