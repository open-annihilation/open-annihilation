// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a kind of package says while it is installed. prompts.cpp writes each
// question and notice once; a kind gives its titles, its sentences and the
// few places where it asks something else.
#pragma once

#include "oa/app/package_install/prompts.hpp"

#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace oa::app::package_install {

namespace detail {

/// Marks an English text of a table, so that the check of the interface
/// catalogue finds it. It is looked up when it is shown.
///
/// @param english the text
/// @return the same text
constexpr std::string_view word(std::string_view english) noexcept {
    return english;
}

} // namespace detail

/// What a kind says for one refusal. A sentence may hold {name}, {file} or
/// {id}, which are all the file or id the problem names, {size}, the problem's
/// size, and {limit}, the size it is measured against: {packed} is that size
/// for a package that unpacks to far more, and {free} for a disk too full.
struct RefusalWords {
    Refusal refusal{};
    std::string_view text{};
    std::string_view unnamed{}; ///< said instead when the problem names nothing; empty for none
    bool detail_first{};        ///< the problem's own detail is said instead when it has one
};

/// What a kind says about the version an update keeps.
struct KeptWords {
    std::string_view installed{}; ///< before a replace: the installed version is kept
    /// The same before another revision of the version, which {installed} numbers.
    /// Empty says `installed`, and so does a revision that is not known.
    std::string_view installed_revision{};
    std::string_view removed{};        ///< a replace removes the kept {backup}
    std::string_view removed_unread{}; ///< a replace removes a kept folder that cannot be read
    std::string_view stays_unread{};   ///< a reinstall leaves such a folder
    std::string_view updated{};        ///< {title} is now {new}, and {old} is kept
    std::string_view rolled_back{};    ///< {title} is back to {new}, and {old} is kept
};

/// The words one kind shows, and what it asks in its own way.
struct KindWords {
    std::string_view installing_title{};
    std::string_view install_title{};
    std::string_view update_title{};
    std::string_view reinstall_title{};
    std::string_view replace_title{};
    std::string_view installed_title{};
    std::string_view updated_title{}; ///< empty: an update says what an install says
    std::string_view refused_title{};
    /// Asks for a new package the player opened: {name}, {english}, {version}, {maps}.
    std::string_view install_question{};
    /// Asks to install the same version again: {title}, {version}, {revision}, {file}.
    std::string_view reinstall_question{};
    std::string_view installed_text{};  ///< {name}, {english}, {version}
    std::string_view how_to_play{};     ///< follows the installed folder; empty for none
    std::string_view how_to_play_now{}; ///< the same when PLAY NOW is offered
    std::string_view played_text{}; ///< what a change does to a game that plays it; empty for none
    std::string_view problems_heading{}; ///< above a manifest's diagnostics; empty for none
    const KeptWords* kept{};
    std::span<const RefusalWords> refusals{}; ///< before the sentences every kind shares
    const KindWords* rest{};  ///< whose refusals are said where this kind has none; null for none
    bool updates_revisions{}; ///< the same version has revisions, which an update names
    bool hides_revisions{};   ///< a kept version is named without its revision
    bool offers_play_now{};   ///< the notices may offer PLAY NOW
    bool detail_is_whole{};   ///< diagnostics are not listed under a detail that was said
    bool no_progress{};       ///< no progress bar, and Cancel is the accented button
    bool quiet_failure{};     ///< a change that failed does not add that nothing was changed
    /// Builds a question the kind asks in its own way and tells whether it did. Null builds none.
    bool (*question)(
        const InstallPlan& plan,
        const Incoming& incoming,
        const std::filesystem::path& root,
        bool played,
        PackagePrompt& made
    ){};
    /// Returns the sentence that asks to replace another version. Null uses the shared one.
    std::string (*replace_question)(
        const InstallPlan& plan, const Incoming& incoming, std::string_view file_name
    ){};
    /// Returns a refusal's sentence, or an empty text for the kind's table. Null uses the table.
    std::string (*refusal)(const Problem& problem){};
};

namespace kind_words {

extern const KindWords mod;
extern const KindWords map;
extern const KindWords language;
extern const KindWords expansion;
extern const KindWords mutator;
extern const KindWords brain;
extern const KindWords key_layout;
extern const KindWords graphics;
extern const KindWords shader;

} // namespace kind_words

namespace detail {

/// Adds CANCEL and the button that goes ahead, which Y answers.
///
/// @param[in,out] made the question
/// @param caption the button's caption, in English
/// @param answer what it answers
/// @param cancel_marked true when Cancel is marked first
void add_choice(PackagePrompt& made, std::string_view caption, Answer answer, bool cancel_marked);

/// Adds what a replace does to the kept versions, and what it does to the game.
///
/// @param[in,out] made the question
/// @param words the kind's words
/// @param plan the plan
/// @param installed what is said of the installed version
/// @param played the target is what the game plays now
void add_replaced(
    PackagePrompt& made,
    const KindWords& words,
    const InstallPlan& plan,
    std::string installed,
    bool played
);

/// Builds a notice with OK alone.
///
/// @param title its title, in English
/// @return the notice, without its text
[[nodiscard]] PackagePrompt notice(std::string_view title);

} // namespace detail

} // namespace oa::app::package_install
