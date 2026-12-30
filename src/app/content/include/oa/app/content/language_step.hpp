// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the first-run setup's language step does with a card, for every host
// of that step: the setup before the game and each game's welcome.
#pragma once

#include "oa/app/content/language_cards.hpp"
#include "oa/app/content/session.hpp"

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app::content {

/// Queues the pack the registries offer for a language.
///
/// @param service the registries
/// @param[in,out] downloads the queue
/// @param tag the language's tag
/// @param install_id asked only for a registry that needs an install ID
/// @param[out] why why it was refused, in English
/// @return true when it was queued
[[nodiscard]] bool queue_language(
    const Service& service,
    Downloads& downloads,
    std::string_view tag,
    const InstallIdSource& install_id,
    std::string& why
);

/// What a host of the language step does for it.
struct LanguageStepHost {
    /// Returns the download queue; null while the host has none.
    std::function<Downloads*()> downloads{};
    /// Queues a pack's download. Returns false, with the reason in English in
    /// `why`, when it was refused.
    std::function<bool(const std::string& tag, std::string& why)> queue{};
    /// Shows a language that can be shown now.
    std::function<void(const std::string& tag)> show{};
    /// Lists the installed packs again after a download; null when the game
    /// lists a pack itself as it is installed.
    std::function<void()> read_installed{};
    /// Tells whether this run also reads language_check_registry; null for no.
    std::function<bool()> checking{};
};

/// What the step's cards are made from, beside the step's own downloads.
struct LanguageStepFacts {
    std::string_view shown{};                         ///< the tag of the language in use
    const Snapshot* catalogues{};                     ///< null before a catalogue is open
    std::span<const OfferedLanguage> offered{};       ///< the packs the registries offer
    const platform::preferences::Values& preferences; ///< they hold the install ID
};

/// The cards and the note over them.
struct LanguageStepView {
    std::vector<ui::first_run::Card> cards{};
    ui::first_run::CatalogueNote note{};
};

/// The language step: the pack the player waits for, and the one that was
/// refused with the reason its card shows.
class LanguageStep {
  public:

    /// Makes the step with nothing asked for.
    ///
    /// @param host what the host does for it
    explicit LanguageStep(LanguageStepHost host) : host_(std::move(host)) {}

    /// Shows the language the player waits for once its pack is there.
    ///
    /// A pack that was installed and still cannot be shown is refused.
    void follow();

    /// Makes the cards, with the download or the refusal on each.
    ///
    /// @param facts what they are made from
    /// @return the cards and the note
    [[nodiscard]] LanguageStepView view(const LanguageStepFacts& facts) const;

    /// Does what a press on a card asks: shows its language, or queues its
    /// pack and waits for it.
    ///
    /// @param card the card
    void pick(const ui::first_run::Card& card);

    /// Stops the download of the card in the middle, and waits for its pack no more.
    ///
    /// @param session the setup
    void cancel(const ui::first_run::Session& session);

    /// Queues the failed or cancelled pack of the card in the middle again.
    ///
    /// @param session the setup
    void retry(const ui::first_run::Session& session);

    /// Takes the refusal off its card.
    void forget_refusal();

  private:

    /// Returns a check's own registry.
    ///
    /// @return its address; empty for players
    [[nodiscard]] std::string_view check_registry() const;

    /// Finds the queued download of a language's pack.
    ///
    /// @param tag the language
    /// @return the download, when the queue holds one
    [[nodiscard]] std::optional<DownloadView> download_of(std::string_view tag) const;

    /// Queues a language's pack and waits for it, or refuses it with the reason.
    ///
    /// @param tag the language
    void get(const std::string& tag);

    /// Puts a refusal on a language's card.
    ///
    /// @param tag the language
    /// @param why the reason, in English; the card shows it in the language of the time
    void refuse(std::string tag, std::string_view why);

    LanguageStepHost host_;
    std::string wanted_{};  ///< the pack asked for, until it can be shown
    std::string refused_{}; ///< the pack that could not be brought
    std::string refusal_{}; ///< why, in the language shown at the time
};

} // namespace oa::app::content
