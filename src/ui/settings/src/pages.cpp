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

std::string mod_detail(const kit::PreferenceModel& model) {
    const KingdomsModChoices choices = kingdoms_mod_choices();
    std::string_view id = kNoMod;
    const auto found = model.values.find(std::string(mods_row_key));
    if (found != model.values.end())
        id = found->second;
    const std::size_t index =
        mod_index(choices, [&](std::size_t at) { return choices.ids[at] == id; });
    if (index == choices.ids.size())
        return {};
    return std::string(choices.details[index]);
}

/// The speech line. The language's own row chooses the words, and this says
/// which language the game's voices are in.
std::string speech_shown(const kit::PreferenceModel& /*model*/) {
    const auto hooks = kingdoms_language_hooks();
    const char* line = hooks.speech == nullptr ? nullptr : hooks.speech("");
    return line == nullptr ? "English" : std::string(line);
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

/// The action a page's button gives back.
///
/// @param request what the button asks
/// @return the action
constexpr kit::ActionId asks(PageRequest request) {
    return static_cast<kit::ActionId>(request);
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
    static const std::array stock_rows{
        kit::preference_choice(
            "profile",
            "Rules",
            mods_row_key.data(),
            "none",
            stock,
            no_mod,
            {"The game's own rules, as 4.0BB plays them."}
        ),
        kit::link<Model>("open", "Open Mods folder", asks(PageRequest::mods))
    };
    const KingdomsModChoices published = kingdoms_mod_choices();
    const bool listed = !published.ids.empty();
    std::span<const Row> mod_rows = stock_rows;
    if (listed) {
        // Replace the rows. A second open of the same dialog must not keep the previous list.
        mods_ = {
            kit::preference_choice(
                "profile", "Rules", mods_row_key.data(), "none", published.ids, published.names
            ),
            kit::text<Model>("about", "About", mod_detail),
            kit::link<Model>("open", "Open Mods folder", asks(PageRequest::mods)),
        };
        mod_rows = mods_;
    }
    static const std::array common{
        kit::link<Model>("saves", "Saves", asks(PageRequest::saves)),
        kit::link<Model>("screenshots", "Screenshots", asks(PageRequest::screenshots)),
        kit::link<Model>("recordings", "Recordings", asks(PageRequest::recordings)),
        kit::link<Model>("mods", "Mods", asks(PageRequest::mods)),
        kit::link<Model>("keys", "Kingdoms key bindings…", asks(PageRequest::keys))
    };
    games_ = {
        kit::text<Model>(
            "playing",
            details.gog ? "Kingdoms (GOG 30BB)" : "Kingdoms",
            [](const Model&) {
                const auto status = current_games();
                for (const auto& game : status.rows)
                    if (game.playing)
                        return game.version + " · Playing";
                return std::string{};
            }
        ),
        kit::text<Model>("speech", "Speech", speech_shown),
        kit::link<Model>("open", "Open game folder", asks(PageRequest::installed))
    };
    if (!details.folder.empty())
        games_.push_back(kit::link<Model>("atlas", "Atlas of Darien", asks(PageRequest::atlas)));
    const auto line = [&](const char* id, std::string_view label) {
        games_.push_back(kit::text<Model>(id, label, [](const Model&) { return std::string{}; }));
    };
    const bool locked = request.during_match || request.command_line_chose;
    if (locked)
        line(
            "locked",
            request.during_match ? "Locked during a game. Switch games from the main menu."
                                 : "Locked by command line"
        );
    else if (picker)
        games_.push_back(
            kit::link<Model>("change", "Change Kingdoms folder…", asks(PageRequest::change))
        );
    if (!details.folder.empty()) {
        line("folder", details.folder);
        line(
            "expansion",
            details.expansion ? "The Iron Plague: installed" : "The Iron Plague: not installed"
        );
    }
    if (request.may_switch(GameShown::totala) == SwitchRefusal::none)
        games_.push_back(
            kit::link<Model>("play", "Play Total Annihilation", asks(PageRequest::play))
        );
    if (!request.both_installed) {
        line("other", "Total Annihilation: not set up");
        if (!locked && picker)
            games_.push_back(
                kit::link<Model>(
                    "locate", request.phone ? "Set up…" : "Locate…", asks(PageRequest::change_ta)
                )
            );
    }
    if (!details.other.empty()) {
        games_.push_back(kit::text<Model>("ta", "Total Annihilation", [](const Model&) {
            return current_games().rows[0].version;
        }));
        line("ta-folder", details.other);
        games_.push_back(kit::link<Model>("ta-open", "Open TA folder", asks(PageRequest::other)));
        if (!locked && picker)
            games_.push_back(
                kit::link<Model>("ta-change", "Change TA folder…", asks(PageRequest::change_ta))
            );
    }
    games_.push_back(
        kit::link<Model>("library", "Manage games in Library", asks(PageRequest::library))
    );
    const auto page = [&](const char* id, const char* title, std::span<const Row> rows) {
        engine_settings::RegisteredPage section;
        section.id = id;
        section.title = title;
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
        page("games", "Games", games_),
        page("mods", "Mods", mod_rows),
        page("common", "Common Tweaks", common)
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
