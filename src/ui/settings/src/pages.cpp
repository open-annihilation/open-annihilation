// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/settings/pages.hpp"

#include "oa/platform/preferences.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/settings/settings.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

namespace oa::ui::settings {
using game_switch::current_games;
using game_switch::GameShown;
using game_switch::OpenRequest;
using game_switch::SwitchRefusal;

namespace {

// OK writes the chosen mod's folder under kModFolder. kNoMod and kModFolder are the same text as
// oa::kingdoms::data::mods::none_id and folder_preference. This screen is
// shared, so it does not include that Kingdoms header.
constexpr char kNoMod[] = "none";
constexpr char kModFolder[] = "open-annihilation.kingdoms.mod-directory";

/// What the Rules row says of No Mod.
constexpr std::string_view kStockRules = "The game's own rules, as 4.0BB plays them.";

template <class Match>
std::size_t mod_index(const KingdomsModChoices& choices, Match match) {
    std::size_t index = 0;
    const std::size_t end = choices.ids.size();
    while (index != end) {
        if (match(index))
            return index;
        ++index;
    }
    return end;
}

/// What the Rules row says of its choice: the mod's own words, or the game's
/// own rules.
///
/// @param model the values the page shows
/// @param line the hint's line, from 0
/// @return the words, before they wrap
std::string mod_detail(const kit::PreferenceModel& model, std::size_t line) {
    if (line != 0)
        return {};
    const KingdomsModChoices choices = kingdoms_mod_choices();
    std::string_view id = kNoMod;
    const auto found = model.values.find(std::string(mods_row_key));
    if (found != model.values.end())
        id = found->second;
    const std::size_t index =
        mod_index(choices, [&](std::size_t at) { return choices.ids[at] == id; });
    if (index == choices.ids.size())
        return std::string(kStockRules);
    return std::string(choices.details[index]);
}

/// What the installation says of its voices: a language, and after a
/// semicolon that the rest is English when some of its files are missing.
///
/// @return the line, in English
std::string speech_line() {
    const auto hooks = kingdoms_language_hooks();
    const char* line = hooks.speech == nullptr ? nullptr : hooks.speech("");
    return line == nullptr ? "English" : std::string(line);
}

/// The Speech row's value. The language's own row chooses the words, and this
/// says which language the game's voices are in.
///
/// @return the language
std::string speech_shown(const kit::PreferenceModel& /*model*/) {
    const std::string line = speech_line();
    return line.substr(0, line.find(';'));
}

/// The mod folder a Mods row's choice stores.
///
/// @param id the row's choice
/// @return the folder; empty for No Mod and for a choice no longer listed
std::string_view mod_folder(std::string_view id) {
    const KingdomsModChoices choices = kingdoms_mod_choices();
    const std::size_t index =
        mod_index(choices, [&](std::size_t at) { return choices.ids[at] == id; });
    return index == choices.ids.size() ? std::string_view{} : choices.folders[index];
}

/// A row of a page: a name, what it holds now, a hint and a button.
///
/// @param id the row's word
/// @param label the name, in English
/// @param value returns what the row holds; null shows none
/// @param caption the button's caption, in English
/// @param button the button's word
/// @param request what the button asks
/// @param hint the hint, in English; it wraps
/// @return the row
kit::PreferenceRow button_row(
    std::string_view id,
    std::string_view label,
    std::string (*value)(const kit::PreferenceModel&),
    std::string_view caption,
    std::string_view button,
    PageRequest request,
    std::string_view hint
) {
    return kit::value_and_button<kit::PreferenceModel>(
        id, label, value, caption, button, static_cast<kit::ActionId>(request), {hint}
    );
}

/// A row that only tells: a name, what it holds and a hint.
///
/// @param id the row's word
/// @param label the name, in English
/// @param value returns what the row holds; null shows none
/// @param hint the hint, in English; it wraps
/// @return the row
kit::PreferenceRow told_row(
    std::string_view id,
    std::string_view label,
    std::string (*value)(const kit::PreferenceModel&),
    std::string_view hint
) {
    auto row = kit::text<kit::PreferenceModel>(id, label, value);
    row.hint = {hint};
    return row;
}

/// A game's row: its name, its version, its folder as the hint and a button
/// that shows that folder.
///
/// @param id the row's word
/// @param label the game's name
/// @param value returns the version
/// @param request asks for the folder to be shown
/// @param folder the folder; empty shows no hint
/// @return the row
kit::PreferenceRow game_row(
    std::string_view id,
    std::string_view label,
    std::string (*value)(const kit::PreferenceModel&),
    PageRequest request,
    std::string_view folder
) {
    auto row = button_row(id, label, value, "Open folder", "open", request, folder);
    row.hint_is_path = true;
    return row;
}

/// The version of the game that runs.
///
/// @return the version, and that it is the one playing
std::string playing_shown(const kit::PreferenceModel& /*model*/) {
    const auto status = current_games();
    for (const auto& game : status.rows)
        if (game.playing)
            return game.version;
    return {};
}

/// The version of Total Annihilation beside this game.
///
/// @return the version
std::string totala_shown(const kit::PreferenceModel& /*model*/) {
    return current_games().rows[0].version;
}

/// Why this run keeps the folder it started with.
///
/// @param request what the game switch can do now
/// @return the reason; empty while another folder can be chosen
std::string_view folder_lock(const OpenRequest& request) {
    if (request.during_match)
        return "Locked during a game. Switch games from the main menu.";
    if (request.command_line_chose)
        return "This start was told which folder to play from. Start Open Annihilation from its "
               "own "
               "icon to choose another.";
    return {};
}

} // namespace

std::span<const engine_settings::RegisteredPage>
KingdomsPages::build(const GameDetails& details, const OpenRequest& request, bool picker) {
    profile_ = request.profile ? *request.profile : std::filesystem::path{};
    request_ = PageRequest::none;
    using Model = kit::PreferenceModel;
    using Row = kit::PreferenceRow;
    using namespace std::literals;
    static constexpr std::array stock{"none"sv};
    static constexpr std::array no_mod{"No Mod"sv};
    const KingdomsModChoices published = kingdoms_mod_choices();
    const bool listed = !published.ids.empty();
    // Replace the rows. A second open of the same dialog must not keep the previous list.
    auto rules =
        listed ? kit::preference_choice(
                     "profile", "Rules", mods_row_key.data(), "none", published.ids, published.names
                 )
               : kit::preference_choice(
                     "profile", "Rules", mods_row_key.data(), "none", stock, no_mod
                 );
    rules.hint_text = mod_detail;
    rules.hint_lines = [](const Model&) { return std::size_t{1}; };
    mods_ = {
        rules,
        button_row(
            "open",
            "Mods folder",
            nullptr,
            "Open folder",
            "open",
            PageRequest::mods,
            "The Kingdoms mods in this folder are the choices of Rules."
        ),
    };
    const std::string_view lock = folder_lock(request);
    games_ = {game_row(
        "playing",
        "Total Annihilation: Kingdoms",
        playing_shown,
        PageRequest::installed,
        details.folder
    )};
    if (!lock.empty())
        games_.push_back(told_row("change", "Kingdoms folder", nullptr, lock));
    else if (picker)
        games_.push_back(button_row(
            "change",
            "Kingdoms folder",
            nullptr,
            "Change…",
            "change",
            PageRequest::change,
            "Play another copy of the game. Kingdoms starts again from the folder you choose."
        ));
    if (!details.folder.empty())
        games_.push_back(told_row(
            "expansion",
            "Iron Plague",
            details.expansion ? [](const Model&) { return std::string("Installed"); }
                              : [](const Model&) { return std::string("Not installed"); },
            details.expansion
                ? "Creon, the Iron Plague campaign and its maps are available."sv
                : "The Iron Plague is not installed in this TA: Kingdoms folder. Creon, the "
                  "Iron Plague campaign and its maps are not available, and games that allow "
                  "Creon cannot be joined."sv
        ));
    games_.push_back(told_row(
        "speech",
        "Speech",
        speech_shown,
        speech_line().find(';') == std::string::npos
            ? "The language your copy of the game speaks."sv
            : "The language your copy of the game speaks. What it lacks is in English."sv
    ));
    if (!details.folder.empty())
        games_.push_back(button_row(
            "atlas",
            "Atlas of Darien",
            nullptr,
            "Open",
            "open",
            PageRequest::atlas,
            "The game's own pages about Darien, its kingdoms and its places."
        ));
    if (!details.other.empty()) {
        games_.push_back(
            game_row("ta", "Total Annihilation", totala_shown, PageRequest::other, details.other)
        );
        if (lock.empty() && picker)
            games_.push_back(button_row(
                "ta-change",
                "Total Annihilation folder",
                nullptr,
                "Change…",
                "change",
                PageRequest::change_ta,
                "Play another copy of Total Annihilation."
            ));
    } else if (!request.both_installed) {
        const auto not_set_up = [](const Model&) { return std::string("Not set up"); };
        if (lock.empty() && picker)
            games_.push_back(button_row(
                "ta",
                "Total Annihilation",
                not_set_up,
                request.phone ? "Set up…" : "Locate…",
                "locate",
                PageRequest::change_ta,
                "Choose the folder Total Annihilation is in to play both games."
            ));
        else
            games_.push_back(told_row(
                "ta",
                "Total Annihilation",
                not_set_up,
                request.during_match
                    ? "To set it up, go to the main menu and choose the game's folder in Settings."sv
                : request.command_line_chose
                    ? "To set it up, start Open Annihilation from its own icon and choose the "
                      "game's folder here."sv
                    : ""sv
            ));
    }
    if (request.may_switch(GameShown::totala) == SwitchRefusal::none)
        games_.push_back(button_row(
            "play",
            "Play Total Annihilation",
            nullptr,
            "Play",
            "play",
            PageRequest::play,
            "Kingdoms closes. Total Annihilation starts at its main menu. Each game keeps its "
            "own settings, saved games and recordings."
        ));
    games_.push_back(button_row(
        "recordings",
        "Recordings",
        nullptr,
        "Open folder",
        "open",
        PageRequest::recordings,
        "Your network games, recorded so that you can watch them again."
    ));
    games_.push_back(button_row(
        "keys",
        "Kingdoms key bindings",
        nullptr,
        "Change…",
        "change",
        PageRequest::keys,
        "Kingdoms' own key table, which gives its orders and menus their keys."
    ));
    games_.push_back(button_row(
        "library",
        "Library",
        nullptr,
        "Open",
        "open",
        PageRequest::library,
        "Both games, and the mods, maps and other extras you add to them."
    ));
    using engine_settings::PageIcon;
    const auto page =
        [&](const char* id, const char* title, PageIcon icon, std::span<const Row> rows) {
            engine_settings::RegisteredPage section;
            section.id = id;
            section.title = title;
            section.icon = icon;
            section.owner = "Kingdoms";
            section.rows = rows.data();
            section.row_count = rows.size();
            section.state = this;
            section.act = [](void* pages, kit::ActionId action) {
                static_cast<KingdomsPages*>(pages)->request_ = static_cast<PageRequest>(action);
            };
            // The Mods row is the one choice these pages hold.
            section.applied = [](void* pages, const char* key, const char* value) {
                if (std::string_view(key) == mods_row_key)
                    static_cast<const KingdomsPages*>(pages)->store_mod(value);
            };
            return section;
        };
    pages_ = {
        page("games", "Games", PageIcon::play, games_),
        page("mods", "Mods", PageIcon::packages, mods_),
    };
    return pages_;
}

std::string KingdomsPages::chosen_mod() const {
    if (profile_.empty())
        return kNoMod;
    const auto saved = oa::platform::preferences::load(profile_);
    const auto stored = saved.find(kModFolder);
    if (stored == saved.end())
        return kNoMod;
    const KingdomsModChoices listed = kingdoms_mod_choices();
    const std::size_t index = mod_index(listed, [&](std::size_t at) {
        return !listed.folders[at].empty() && listed.folders[at] == stored->second;
    });
    return index == listed.ids.size() ? kNoMod : std::string(listed.ids[index]);
}

void KingdomsPages::store_mod(std::string_view row_choice) const {
    if (profile_.empty())
        return;
    auto saved = oa::platform::preferences::load(profile_);
    const std::string_view folder = mod_folder(row_choice);
    if (folder.empty())
        saved.erase(kModFolder);
    else
        saved[kModFolder] = folder;
    oa::platform::preferences::save(profile_, saved);
}

} // namespace oa::ui::settings
