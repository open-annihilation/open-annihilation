// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Both games use the same decisions and questions before opening an expansion.
// Each game supplies its own files, mod and catalogue.
#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// Settings › Updates' Check for updates, as the preferences store it.
inline constexpr std::string_view kUpdateCheckKey = "open-annihilation.update-check";

/// The Library's check for content updates, as the preferences store it.
inline constexpr std::string_view kCatalogueCheckKey = "open-annihilation.content-updates";

/// The word either key holds when its check is off.
inline constexpr std::string_view kCheckOffWord = "never";

/// The word Turn on stores in a key whose check was off.
inline constexpr std::string_view kCheckOnWord = "automatically";

/// What the caller asks when an entry begins.
///
/// The sentences are already in the language the player is reading. An empty
/// registry uses the first catalogue that lists the package.
struct ExpansionEntryAsk {
    std::string registry{}; ///< registry id; empty searches every catalogue
    std::string key{};      ///< the package id
    /// The update question; "{version}" is replaced by the offered release.
    std::string question{};
    std::string update_label{}; ///< the button that takes the update
    std::string cancel_label{}; ///< the button that stays on the menu
    std::string ok_label{};     ///< the button that closes a failure
    std::string progress{};     ///< the progress line; "{percent}" is replaced
    /// The lines a player reads while the entry works and asks nothing.
    std::string files_line{};   ///< the game's files are being checked
    std::string feed_line{};    ///< the update feed has not answered
    std::string package_line{}; ///< the catalogues have not answered
    std::string restart_line{}; ///< the game is about to start again
    /// The question that asks to turn the online features on.
    std::string services_question{};
    /// The same question when it also names one registry's install ID.
    /// "{registry}" is that registry's name.
    std::string services_and_id_question{};
    /// The question that names only that registry's install ID.
    /// "{registry}" is that registry's name.
    std::string install_id_question{};
    std::string turn_on_label{}; ///< the button that turns them on and goes on
    /// The sentence a failed update check shows.
    std::string retry_question{};
    std::string retry_label{}; ///< the button that checks again
    /// When true, nobody can answer: "-y", a headless or unattended run, a
    /// check. The online features and the update are not asked about and no
    /// setting changes: the log says what a player would have been asked,
    /// and the entry goes on as such a run always has. The package is still
    /// brought up to date, and no question ever holds the entry.
    bool quiet{false};
    /// When true, this entry is the one a restart carried. A package it
    /// still has to install then stops it instead of restarting again.
    bool carried{false};
    /// When true, the run is one of the game's own checks. It asks only the
    /// registries the player added for their lists, never takes the package
    /// from a built-in registry (registry_reached), and starts no update
    /// check of its own unless the run named a feed.
    bool own_check{false};
    /// When true, a check that has not answered does not hold the entry. A
    /// result already in hand is still taken, and a missing package is still
    /// fetched. An offer already in hand is declined so the entry can go on.
    /// A player still reads the services setting and the game files. When
    /// false, the entry waits for the menu to settle and for the check to
    /// answer, and that wait ends on its own if the check does not.
    bool skip_unanswered_check{false};
    /// When true, a fetch or a failure is reported on the caller's screen
    /// instead of a question on the menu. When the caller cannot show that
    /// screen, it turns this off and the question is used.
    bool report_on_screen{false};
    /// The question that asks to switch a mod off after the update check.
    /// Empty when no mod is playing. The sentence is already translated.
    std::string mod_question{};
    std::string mod_switch_label{}; ///< the button that switches the mod off
    std::string mod_cancel_label{}; ///< the button that keeps the mod
    /// When true, the mod is switched off with no question. A run that
    /// cannot ask sets this.
    bool mod_switch_quietly{false};
    /// When true, the command line named the mod, so the entry does not
    /// switch it off. A player reads `mod_question` on one button. A run
    /// that cannot ask stays on the menu and does not restart.
    bool mod_command_line{false};
    /// The mod folder, as a path. Empty when no mod is playing, and when
    /// the command line named the mod.
    std::string mod_folder{};
    /// The name the question shows.
    std::string mod_name{};
};

/// A mod was chosen for this run.
///
/// A simulation change with no chosen profile and no chosen folder is not a
/// mod.
///
/// @param profile_set the run was given a mod profile
/// @param layered_folder a mod folder is layered over the game
/// @return true when one of those is set
[[nodiscard]] inline bool chosen_mod(bool profile_set, bool layered_folder) noexcept {
    return profile_set || layered_folder;
}

/// What is playing when an entry is requested.
enum class PlayedMod {
    none,    ///< no mod was chosen
    own,     ///< the expansion's own profile
    foreign, ///< another profile, or a mod folder with no profile
};

/// Who is asking to enter.
enum class EntryWay {
    player, ///< the player can answer a question
    quiet,  ///< a run with nobody to ask, or one that enters on its own
};

/// What the entry does about a mod.
enum class EntryDecision {
    proceed,        ///< no question; the entry goes on
    ask,            ///< the question is shown
    switch_quietly, ///< the mod is switched off with no question
    command_notice, ///< the command line named the mod; the player is told
    command_stay,   ///< the command line named the mod; a quiet run stays
};

/// What one answer to the mod question does.
enum class ModAnswer {
    switch_off, ///< Switch off and enter
    cancel,     ///< Cancel
};

/// The effect of that answer, before the restart.
enum class ModEffect {
    switch_off, ///< switch the mod off and remember it
    stay,       ///< keep the mod and stay on the menu
};

/// The one-shot entry and the remembered mod, as the preferences keep them.
struct EntryCarry {
    bool pending{false};    ///< the next run enters once
    bool remembered{false}; ///< a mod was switched off and is still remembered
};

/// Whether leaving asks to switch the remembered mod back on.
enum class LeaveDecision {
    ask,  ///< the question is shown
    skip, ///< nothing is asked
};

/// What one answer to the leave question is.
enum class LeaveAnswer {
    switch_on, ///< Switch on
    not_now,   ///< Not now
};

/// The effect of that answer.
struct LeaveEffect {
    bool switch_on{false}; ///< switch the remembered mod back on
    bool forget{false};    ///< forget the remembered mod
};

/// Decides what an entry does about the mod that is playing.
///
/// No chosen mod, and the expansion's own profile, go on. Another mod asks
/// when the player can answer, and is switched off with no question when
/// they cannot. A mod the command line named is never switched off: the
/// player is told, and a quiet run stays without a question.
///
/// @param played what is playing
/// @param way who is asking
/// @param command_line the command line named the mod
/// @return the decision
[[nodiscard]] inline EntryDecision
decide_mod_entry(PlayedMod played, EntryWay way, bool command_line = false) noexcept {
    if (played == PlayedMod::foreign && command_line) {
        if (way == EntryWay::quiet)
            return EntryDecision::command_stay;
        return EntryDecision::command_notice;
    }
    if (played != PlayedMod::foreign)
        return EntryDecision::proceed;
    if (way == EntryWay::quiet)
        return EntryDecision::switch_quietly;
    return EntryDecision::ask;
}

/// Applies Switch off and enter, or Cancel.
///
/// Switch off remembers the mod. It saves the one-shot entry only when
/// `one_shot` is set. A quiet switch leaves that clear, because that run
/// enters again on its own. Cancel changes neither.
///
/// @param answer the button
/// @param[in,out] carry the one-shot and the remembered mod
/// @param one_shot true to save the one-shot entry
/// @return what the entry does
inline ModEffect
apply_mod_entry_answer(ModAnswer answer, EntryCarry& carry, bool one_shot = true) noexcept {
    if (answer != ModAnswer::switch_off)
        return ModEffect::stay;
    if (one_shot)
        carry.pending = true;
    carry.remembered = true;
    return ModEffect::switch_off;
}

/// Takes the one-shot entry, once.
///
/// @param[in,out] carry the one-shot and the remembered mod
/// @return true the one time a request was waiting
inline bool take_entry_request(EntryCarry& carry) noexcept {
    if (!carry.pending)
        return false;
    carry.pending = false;
    return true;
}

/// Decides whether leaving asks about the remembered mod.
///
/// It asks once, and only when a mod was switched off and is still remembered.
///
/// @param remembered a mod is still remembered
/// @param already_asked this run already asked
/// @return the decision
[[nodiscard]] inline LeaveDecision decide_mod_leave(bool remembered, bool already_asked) noexcept {
    if (!remembered || already_asked)
        return LeaveDecision::skip;
    return LeaveDecision::ask;
}

/// Applies Switch on or Not now. Either answer forgets the remembered mod.
///
/// @param answer the button
/// @return what the answer does
[[nodiscard]] inline LeaveEffect apply_mod_leave(LeaveAnswer answer) noexcept {
    LeaveEffect effect;
    effect.switch_on = answer == LeaveAnswer::switch_on;
    effect.forget = true;
    return effect;
}

/// Whether the two checks the online features are made of are on.
struct OnlineChecks {
    bool updates{true};   ///< Check for updates is not Never
    bool catalogue{true}; ///< the check for content updates is not Never
};

/// Reads both checks from stored preferences.
///
/// A key that is absent, or holds anything but kCheckOffWord, is on.
///
/// @param values the preferences, a map of key to value
/// @return both checks
template <typename Values>
[[nodiscard]] OnlineChecks read_online_checks(const Values& values) {
    const auto off = [&values](std::string_view key) {
        const auto found = values.find(std::string(key));
        return found != values.end() && found->second == kCheckOffWord;
    };
    OnlineChecks checks;
    checks.updates = !off(kUpdateCheckKey);
    checks.catalogue = !off(kCatalogueCheckKey);
    return checks;
}

/// Turns both checks on in stored preferences.
///
/// A check that is off becomes kCheckOnWord. A check already on keeps the
/// word the player chose.
///
/// @param[in,out] values the preferences, a map of key to value
template <typename Values>
void turn_on_online_checks(Values& values) {
    for (const std::string_view key : {kUpdateCheckKey, kCatalogueCheckKey}) {
        auto found = values.find(std::string(key));
        if (found != values.end() && found->second == kCheckOffWord)
            found->second = std::string(kCheckOnWord);
    }
}

/// What the entry does about the online features.
enum class ServicesDecision {
    proceed, ///< the checks are on, and no needed install ID is off
    ask,     ///< a player is asked to turn them on
    note,    ///< a quiet run logs the question and goes on as it always has
};

/// The install ID of the registry the entry picked, when that registry is known.
///
/// A registry that is not known yet, or whose descriptor does not require an
/// install ID, is not part of the question. An off key for any other
/// registry is not read.
struct InstallIdFeature {
    bool needed{false}; ///< the picked registry requires an install ID
    bool off{false};    ///< that registry's install ID is off
};

/// Which sentence asks about the online features.
enum class ServicesWording {
    checks,        ///< the update check and the catalogue check
    checks_and_id, ///< those checks and the registry's install ID
    install_id,    ///< the registry's install ID alone
};

/// The question the entry would ask, and which features that sentence names.
struct NamedServices {
    ServicesDecision decision{ServicesDecision::proceed}; ///< ask, note or go on
    ServicesWording wording{ServicesWording::checks};     ///< which sentence
    bool names_updates{false};                            ///< the sentence names the update check
    bool names_catalogue{false};  ///< the sentence names the catalogue check
    bool names_install_id{false}; ///< the sentence names the install ID
};

/// Decides what the entry does about the online features, and which it names.
///
/// Either check being off names both checks, which is the sentence the
/// checks have always used. A needed install ID that is off is named with
/// them when a check is also off, and on its own when the checks are on.
/// An install ID that is not required is never named, even when its key is
/// off.
///
/// @param checks the two checks
/// @param feature the picked registry's install ID; empty when it is not known
/// @param way who is asking
/// @return the decision and the sentence
[[nodiscard]] inline NamedServices
named_services(OnlineChecks checks, InstallIdFeature feature, EntryWay way) noexcept {
    NamedServices named;
    const bool checks_off = !checks.updates || !checks.catalogue;
    const bool id_off = feature.needed && feature.off;
    if (!checks_off && !id_off)
        return named;
    named.decision = way == EntryWay::quiet ? ServicesDecision::note : ServicesDecision::ask;
    named.names_updates = checks_off;
    named.names_catalogue = checks_off;
    named.names_install_id = id_off;
    if (checks_off && id_off)
        named.wording = ServicesWording::checks_and_id;
    else if (id_off)
        named.wording = ServicesWording::install_id;
    else
        named.wording = ServicesWording::checks;
    return named;
}

/// Decides what the entry does about the online features.
///
/// @param checks the two checks
/// @param way who is asking
/// @param feature the picked registry's install ID; empty when it is not known
/// @return proceed when nothing is off; otherwise ask a player, and note a quiet run
[[nodiscard]] inline ServicesDecision
decide_services(OnlineChecks checks, EntryWay way, InstallIdFeature feature = {}) noexcept {
    return named_services(checks, feature, way).decision;
}

/// The answers to the question about the online features.
enum class ServicesAnswer {
    turn_on, ///< Turn on
    cancel,  ///< Cancel
};

/// The effect of that answer.
enum class ServicesEffect {
    save_and_go_on, ///< both checks are on now; save them and go on
    stay,           ///< nothing changes, and the player stays on the menu
};

/// Applies Turn on or Cancel.
///
/// @param answer the button
/// @param[in,out] checks the two checks; Turn on sets both on
/// @return what the entry does
inline ServicesEffect apply_services_answer(ServicesAnswer answer, OnlineChecks& checks) noexcept {
    if (answer != ServicesAnswer::turn_on)
        return ServicesEffect::stay;
    checks.updates = true;
    checks.catalogue = true;
    return ServicesEffect::save_and_go_on;
}

/// What the update check said for the player's channel.
enum class FeedAnswer {
    up_to_date, ///< nothing newer is out
    newer,      ///< a newer release is out
    failed,     ///< the check failed: offline, or the feed could not be reached or read
    unanswered, ///< the check has not answered yet
};

/// What the entry does with that answer.
enum class UpdateDecision {
    proceed,    ///< go on to the mod and the package
    ask_update, ///< ask Update or Cancel
    ask_retry,  ///< say the check failed, with Try again or Cancel
    wait,       ///< wait for the answer
    note,       ///< a quiet run logs the question and goes on without the update
};

/// Decides what the entry does with the update check's answer.
///
/// A player never goes on without an answer, and never on an older version.
/// A quiet run is never held: it goes on as such a run always has.
///
/// @param answer the check's answer
/// @param way who is asking
/// @return the decision
[[nodiscard]] inline UpdateDecision decide_update(FeedAnswer answer, EntryWay way) noexcept {
    if (answer == FeedAnswer::up_to_date)
        return UpdateDecision::proceed;
    if (way == EntryWay::quiet)
        return answer == FeedAnswer::newer ? UpdateDecision::note : UpdateDecision::proceed;
    if (answer == FeedAnswer::newer)
        return UpdateDecision::ask_update;
    if (answer == FeedAnswer::failed)
        return UpdateDecision::ask_retry;
    return UpdateDecision::wait;
}

/// The answers to the update question. There is no Not now.
enum class UpdateAnswer {
    update, ///< Update
    cancel, ///< Cancel
};

/// The effect of that answer.
enum class UpdateEffect {
    download_and_restart, ///< the release downloads, installs and starts the game again
    open_page,            ///< the release's page opens, and the entry stops
    stay,                 ///< the player stays on the menu
};

/// Applies Update or Cancel.
///
/// Update in place saves the one-shot entry, so the run the update starts
/// enters on its own. A release offered only on its page opens that page:
/// the player installs it by hand, and nothing is carried.
///
/// @param answer the button
/// @param in_place this copy can download and install the release itself
/// @param[in,out] carry the one-shot entry
/// @return what the entry does
inline UpdateEffect
apply_update_answer(UpdateAnswer answer, bool in_place, EntryCarry& carry) noexcept {
    if (answer != UpdateAnswer::update)
        return UpdateEffect::stay;
    if (!in_place)
        return UpdateEffect::open_page;
    carry.pending = true;
    return UpdateEffect::download_and_restart;
}

/// The answers to the failed check's question.
enum class RetryAnswer {
    try_again, ///< Try again
    cancel,    ///< Cancel
};

/// The effect of that answer.
enum class RetryEffect {
    check_again, ///< the update check runs again, and the entry waits for it
    stay,        ///< the player stays on the menu
};

/// Applies Try again or Cancel.
///
/// @param answer the button
/// @return what the entry does
[[nodiscard]] inline RetryEffect apply_retry_answer(RetryAnswer answer) noexcept {
    return answer == RetryAnswer::try_again ? RetryEffect::check_again : RetryEffect::stay;
}

/// Reports whether an entry asks a registry for its current list, and may
/// take the package from it.
///
/// Every entry does, a quiet one too (-y, a headless or unattended run that
/// plays, such as a test machine on a live server), so a newly published
/// package reaches it on its own. One of the game's own checks reaches only
/// the registries the player added, never a built-in one, so a check never
/// contacts a live server.
///
/// @param built_in the registry is one the game ships with
/// @param own_check the run is one of the game's own checks
/// @return true when the registry is asked and its package may be taken
[[nodiscard]] inline bool registry_reached(bool built_in, bool own_check) noexcept {
    return !(built_in && own_check);
}

/// What an expansion's record says about the package the registries list.
enum class CopyState {
    current,    ///< the record names that package
    missing,    ///< no complete copy is installed
    unrecorded, ///< a complete copy whose record names no package
    changed,    ///< the record names another package
};

/// What the entry does about the package.
enum class PackageAction {
    use_installed, ///< the copy installed is used as it is
    fetch,         ///< the package is downloaded and installed
    stop,          ///< nothing can be installed: the catalogue's message is shown
};

/// Decides whether the entry fetches the package.
///
/// `listed` counts only registries the entry reaches (registry_reached). A
/// copy that is not current is replaced from such a registry, whoever is
/// asking. With nothing listed, a copy installed is used, and a missing one
/// stops the entry.
///
/// @param copy what the record says
/// @param listed a registry the entry reaches lists the package
/// @return the action
[[nodiscard]] inline PackageAction decide_package_fetch(CopyState copy, bool listed) noexcept {
    if (copy == CopyState::current)
        return PackageAction::use_installed;
    if (listed)
        return PackageAction::fetch;
    return copy == CopyState::missing ? PackageAction::stop : PackageAction::use_installed;
}

/// The questions the entry asks before the package.
enum class EntryQuestion {
    services, ///< turn the online features on
    update,   ///< a newer Open Annihilation is out
    retry,    ///< the update check failed
};

/// One of those questions: its sentence and its only two buttons.
struct EntryQuestionLook {
    std::string word{};          ///< the question's word on the layer
    std::string paragraph{};     ///< the sentence
    std::string primary_label{}; ///< the first button, which goes on
    std::string primary_id{};    ///< its name
    std::string cancel_label{};  ///< the second button, which stays on the menu
    std::string cancel_id{};     ///< its name
};

/// Replaces the first `token` in a sentence.
///
/// @param pattern the sentence, already translated
/// @param token the token, such as "{version}"
/// @param value what replaces it
/// @return the sentence to show
[[nodiscard]] inline std::string
fill_entry_token(std::string_view pattern, std::string_view token, std::string_view value) {
    std::string text(pattern);
    const std::size_t at = text.find(token);
    if (at != std::string::npos)
        text.replace(at, token.size(), value);
    return text;
}

/// The sentence the online-features question shows.
///
/// The checks' sentence is unchanged. The other two replace "{registry}"
/// with the registry's name.
///
/// @param ask the sentences
/// @param wording which sentence
/// @param registry_name the registry's name
/// @return the sentence to show
[[nodiscard]] inline std::string services_sentence(
    const ExpansionEntryAsk& ask, ServicesWording wording, std::string_view registry_name
) {
    switch (wording) {
    case ServicesWording::checks_and_id:
        return fill_entry_token(ask.services_and_id_question, "{registry}", registry_name);
    case ServicesWording::install_id:
        return fill_entry_token(ask.install_id_question, "{registry}", registry_name);
    case ServicesWording::checks:
        break;
    }
    return ask.services_question;
}

/// Names the features to ask about. A quiet entry records the same sentence
/// the player would see and continues without changing the settings.
///
/// @param checks the saved update and catalogue choices
/// @param feature whether the selected registry needs an install ID
/// @param way who is entering
/// @param ask the game's words
/// @param registry the name shown for that registry
/// @param note where a quiet run records the question
/// @return the question still needing an answer, if any
template <class Note>
[[nodiscard]] std::optional<NamedServices> services_to_confirm(
    OnlineChecks checks,
    InstallIdFeature feature,
    EntryWay way,
    const ExpansionEntryAsk& ask,
    std::string_view registry,
    Note note
) {
    const auto named = named_services(checks, feature, way);
    if (named.decision == ServicesDecision::ask)
        return named;
    if (named.decision == ServicesDecision::note)
        note(services_sentence(ask, named.wording, registry));
    return std::nullopt;
}

/// What the entry does while it asks nothing.
enum class EntryWork : uint8_t {
    files,   ///< it checks the game's files
    feed,    ///< it waits for the update feed
    package, ///< it waits for the catalogues
    restart, ///< it starts the game again
};

/// The line that tells a player what the entry is doing.
///
/// @param work what it does
/// @param ask the sentences
/// @return the line to show
[[nodiscard]] inline const std::string&
entry_work_line(EntryWork work, const ExpansionEntryAsk& ask) {
    switch (work) {
    case EntryWork::files:
        return ask.files_line;
    case EntryWork::feed:
        return ask.feed_line;
    case EntryWork::package:
        return ask.package_line;
    case EntryWork::restart:
        break;
    }
    return ask.restart_line;
}

/// Builds one of the questions the entry asks before the package.
///
/// Each has two buttons: the one that goes on (Turn on, Update, Try again)
/// and Cancel.
///
/// @param which the question
/// @param ask the sentences
/// @param version the offered release's version, for the update question
/// @return the question
[[nodiscard]] inline EntryQuestionLook
entry_question(EntryQuestion which, const ExpansionEntryAsk& ask, std::string_view version) {
    EntryQuestionLook look;
    look.cancel_label = ask.cancel_label;
    look.cancel_id = "cancel";
    switch (which) {
    case EntryQuestion::services:
        look.word = "expansion-services";
        look.paragraph = ask.services_question;
        look.primary_label = ask.turn_on_label;
        look.primary_id = "turn-on";
        break;
    case EntryQuestion::update:
        look.word = "expansion-update";
        look.paragraph = fill_entry_token(ask.question, "{version}", version);
        look.primary_label = ask.update_label;
        look.primary_id = "update";
        break;
    case EntryQuestion::retry:
        look.word = "expansion-retry";
        look.paragraph = ask.retry_question;
        look.primary_label = ask.retry_label;
        look.primary_id = "try-again";
        break;
    }
    return look;
}

/// Looks up the questions asked on the way into either game.
///
/// @param text the interface catalogue in use
/// @return the sentences and button captions for this visit
template <typename Lookup>
[[nodiscard]] ExpansionEntryAsk entry_prompts(Lookup text) {
    ExpansionEntryAsk ask;
    ask.question =
        text("Open Annihilation {version} is out. The Boneyards needs the latest version.");
    ask.update_label = text("Update");
    ask.cancel_label = text("Cancel");
    ask.ok_label = text("OK");
    ask.services_question = text(
        "The Boneyards needs Open Annihilation's online features: update checks and the content "
        "catalogue. Turn them on and continue?"
    );
    ask.services_and_id_question = text(
        "The Boneyards needs Open Annihilation's online features: update checks, the content "
        "catalogue and {registry}'s install ID. Turn them on and continue?"
    );
    ask.install_id_question =
        text("The Boneyards needs {registry}'s install ID turned on. Turn it on and continue?");
    ask.turn_on_label = text("Turn on");
    ask.retry_question = text("Open Annihilation could not check for updates.");
    ask.retry_label = text("Try again");
    return ask;
}

/// Prepares the question about a mod. A command-line choice cannot be changed.
///
/// @param[in,out] ask the entry's sentences
/// @param decision whether and how the mod can be switched off
/// @param folder the chosen mod's folder
/// @param name the mod name to show
/// @param question the game's question with a {mod} slot
/// @param text the interface catalogue in use
template <typename Lookup>
void set_entry_mod(
    ExpansionEntryAsk& ask,
    EntryDecision decision,
    std::string_view folder,
    std::string_view name,
    std::string_view question,
    Lookup text
) {
    if (decision == EntryDecision::proceed)
        return;
    if (decision == EntryDecision::command_notice || decision == EntryDecision::command_stay) {
        ask.mod_command_line = true;
        ask.mod_switch_quietly = decision == EntryDecision::command_stay;
        ask.mod_question = text(
            "Start Open Annihilation without the mod on its command line to enter the Boneyards."
        );
        return;
    }
    ask.mod_name = name;
    ask.mod_folder = folder;
    ask.mod_switch_quietly = decision == EntryDecision::switch_quietly;
    ask.mod_switch_label = text("Switch off and enter");
    ask.mod_cancel_label = text("Cancel");
    ask.mod_question = fill_entry_token(text(question), "{mod}", name);
}

} // namespace oa::app
