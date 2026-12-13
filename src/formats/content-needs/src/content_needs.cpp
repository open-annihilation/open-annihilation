// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/content_needs.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace oa::formats::content_needs {
namespace {

namespace oamod = oa::formats::oamod;
using oamod::KeyProblem;
using oamod::Node;
using oamod::NodeKind;
using oamod::TextPosition;

/// The most ids one key lists. There are fewer built-in bundles than this.
constexpr std::size_t most_ids = 16;

/// The base a manifest used to name, before supportedGames.
constexpr std::string_view legacy_base_text = "ta-3.1c";

/// A built-in bundle this reader knows. The English names and which game an
/// expansion extends are the content table's. A base game's title is its
/// full game. An expansion's title is empty.
struct Entry {
    std::string_view id{};
    std::string_view english_name{};
    bool base_game{false};
    std::string_view extends[2]{};
    std::string_view title{};
};

/// Built-in base games and expansions, in the content table's order.
constexpr Entry k_catalog[] = {
    {"totala", "Total Annihilation 3.1c", true, {}, "totala"},
    {"totala-demo", "Total Annihilation demo", true, {}, "totala"},
    {"campaign", "Campaign", false, {"totala"}, {}},
    {"core-contingency", "Core Contingency", false, {"totala"}, {}},
    {"battle-tactics", "Battle Tactics", false, {"totala"}, {}},
    {"music", "Music", false, {"totala"}, {}},
    {"cavedog-units", "Cavedog units", false, {"totala"}, {}},
    {"cavedog-tilesets", "Cavedog tilesets", false, {"totala"}, {}},
    {"boneyards", "The Boneyards", false, {"totala"}, {}},
    {"kingdoms", "Total Annihilation: Kingdoms", true, {}, "kingdoms"},
    {"iron-plague", "Iron Plague", false, {"kingdoms"}, {}},
    {"kingdoms-demo", "Total Annihilation: Kingdoms demo", true, {}, "kingdoms"},
};

/// Finds a catalog row.
///
/// @param id a bundle id
/// @return the row, or null
const Entry* find_entry_id(std::string_view id) noexcept {
    for (const Entry& entry : k_catalog) {
        if (entry.id == id)
            return &entry;
    }
    return nullptr;
}

/// The full game a base id, a demo id or a profile id belongs to.
///
/// An expansion's id and an id this table does not know are empty.
///
/// @param id a bundle id, a demo id or a profile id
/// @return the full game's id, or empty
std::string_view title_of(std::string_view id) noexcept {
    if (id == "totala" || id == "totala-demo" || id == "ta-3.1c")
        return "totala";
    if (id == "kingdoms" || id == "kingdoms-demo" || id == "tak-30bb")
        return "kingdoms";
    return {};
}

/// The bundle id a known requires.base reads as. Empty when it is not known.
///
/// A profile id and the full game read as the full game. A demo reads as the
/// demo.
///
/// @param text the value
/// @return the bundle id, or empty
std::string bundle_for_base_text(std::string_view text) {
    if (text == "ta-3.1c" || text == "totala")
        return "totala";
    if (text == "tak-30bb" || text == "kingdoms")
        return "kingdoms";
    if (text == "totala-demo" || text == "kingdoms-demo")
        return std::string{text};
    return {};
}

/// The English name of a bundle. An unknown id is returned as it was given.
///
/// @param id a bundle id
/// @return the name
std::string english_name(std::string_view id) {
    const Entry* entry = find_entry_id(id);
    if (entry == nullptr)
        return std::string{id};
    return std::string{entry->english_name};
}

/// Joins English names in the order given.
///
/// @param ids bundle ids
/// @return the names, separated by ", "
std::string english_list(const std::vector<std::string>& ids) {
    std::string out;
    for (const std::string& id : ids) {
        if (!out.empty())
            out += ", ";
        out += english_name(id);
    }
    return out;
}

/// Tells whether any supported game belongs to the same title as `base`.
///
/// @param base a base-game id
/// @param games supported games
/// @return true when one of them shares its title
bool shares_title(std::string_view base, const std::vector<std::string>& games) noexcept {
    const std::string_view wanted = title_of(base);
    if (wanted.empty())
        return false;
    for (const std::string& id : games) {
        if (title_of(id) == wanted)
            return true;
    }
    return false;
}

/// The key a package writes for the games it runs with.
constexpr std::string_view games_key = "supportedGames";

/// The key a package writes for the expansions it needs.
constexpr std::string_view expansions_key = "requiredExpansions";

/// Appends one problem.
///
/// @param problems the list
/// @param position where the value starts
/// @param path the key's path
/// @param message what is wrong
void add_problem(
    std::vector<KeyProblem>& problems, TextPosition position, std::string path, std::string message
) {
    problems.push_back(KeyProblem{position, std::move(path), std::move(message)});
}

/// The base games, in the built-in order.
///
/// @return their ids
std::vector<std::string> every_base_game() {
    std::vector<std::string> games;
    for (const Entry& entry : k_catalog) {
        if (entry.base_game)
            games.emplace_back(entry.id);
    }
    return games;
}

/// The games an omitted supportedGames means.
///
/// @param when_omitted the caller's default
/// @param legacy_base true when requires.base is ta-3.1c
/// @return those ids
std::vector<std::string> omitted_games(GamesWhenOmitted when_omitted, bool legacy_base) {
    if (legacy_base || when_omitted == GamesWhenOmitted::totala)
        return {"totala"};
    return every_base_game();
}

/// Reads one id list.
///
/// @param node the value
/// @param key the key's name
/// @param empty_message what an empty list gets wrong; empty when an empty list is none
/// @param[out] ids the ids, when the whole list passed
/// @param problems the problems
/// @return true when the list passed
bool read_id_list(
    const Node& node,
    std::string_view key,
    std::string_view empty_message,
    std::vector<std::string>& ids,
    std::vector<KeyProblem>& problems
) {
    if (node.kind != NodeKind::sequence) {
        add_problem(
            problems, node.position, std::string{key}, std::string{key} + " must be a list of ids"
        );
        return false;
    }
    if (node.children.empty()) {
        if (!empty_message.empty())
            add_problem(problems, node.position, std::string{key}, std::string{empty_message});
        return empty_message.empty();
    }
    if (node.children.size() > most_ids) {
        add_problem(
            problems,
            node.position,
            std::string{key},
            std::string{key} + " lists " + std::to_string(node.children.size()) + " ids; at most " +
                std::to_string(most_ids)
        );
        return false;
    }
    std::vector<std::string> read;
    bool passed = true;
    for (std::size_t index = 0; index < node.children.size(); ++index) {
        const Node& item = node.children[index];
        const std::string path = std::string{key} + "[" + std::to_string(index) + "]";
        if (item.kind != NodeKind::string || item.text.empty()) {
            add_problem(problems, item.position, path, path + " must be an id");
            passed = false;
            continue;
        }
        bool repeated = false;
        for (const std::string& earlier : read) {
            if (earlier == item.text) {
                repeated = true;
                break;
            }
        }
        if (repeated) {
            add_problem(problems, item.position, path, path + ": '" + item.text + "' is repeated");
            passed = false;
            continue;
        }
        read.push_back(item.text);
    }
    if (!passed)
        return false;
    ids = std::move(read);
    return true;
}

/// Tells whether an expansion extends one of the supported games.
///
/// @param expansion the expansion
/// @param games the supported games
/// @return true when it extends one of them
bool extends_supported(const Entry& expansion, const std::vector<std::string>& games) {
    for (const std::string_view game : expansion.extends) {
        if (game.empty())
            continue;
        for (const std::string& supported : games) {
            if (supported == game)
                return true;
        }
    }
    return false;
}

/// Checks that each id is a bundle of the kind the key asks for.
///
/// @param key the key's name
/// @param base_game true when each id must be a base game
/// @param kind_name the words a player reads for that kind
/// @param ids the ids
/// @param position where the list starts, for an id the table does not hold
/// @param problems the problems
/// @return true when every id is of that kind
bool check_kind(
    std::string_view key,
    bool base_game,
    std::string_view kind_name,
    const std::vector<std::string>& ids,
    TextPosition position,
    std::vector<KeyProblem>& problems
) {
    bool passed = true;
    for (std::size_t index = 0; index < ids.size(); ++index) {
        const std::string& id = ids[index];
        const Entry* entry = find_entry_id(id);
        if (entry != nullptr && entry->base_game == base_game)
            continue;
        const std::string path = std::string{key} + "[" + std::to_string(index) + "]";
        add_problem(
            problems, position, path, path + ": '" + id + "' is not " + std::string{kind_name}
        );
        passed = false;
    }
    return passed;
}

} // namespace

void read_content_needs(
    const Node& root,
    const Node* requires_block,
    GamesWhenOmitted when_omitted,
    ContentNeeds& needs,
    std::vector<KeyProblem>& problems
) {
    needs = {};
    const Node* base = nullptr;
    if (requires_block != nullptr) {
        base = oamod::find_entry(*requires_block, "base");
        if (base != nullptr && base->kind == NodeKind::string) {
            const std::string id = bundle_for_base_text(base->text);
            if (!id.empty()) {
                needs.requires_base = base->text;
                needs.named_base = id;
                needs.legacy_base = base->text == legacy_base_text;
            }
        }
    }

    const Node* games = oamod::find_entry(root, games_key);
    std::vector<std::string> written_games;
    bool games_ok = true;
    if (games != nullptr) {
        games_ok = read_id_list(
            *games,
            games_key,
            "supportedGames must list at least one base game",
            written_games,
            problems
        );
        if (games_ok) {
            games_ok = check_kind(
                games_key, true, "a base game", written_games, games->position, problems
            );
        }
        needs.games_written = games_ok;
    }

    const Node* expansions = oamod::find_entry(root, expansions_key);
    std::vector<std::string> written_expansions;
    bool expansions_ok = true;
    if (expansions != nullptr) {
        expansions_ok = read_id_list(*expansions, expansions_key, {}, written_expansions, problems);
        if (expansions_ok) {
            expansions_ok = check_kind(
                expansions_key,
                false,
                "an expansion",
                written_expansions,
                expansions->position,
                problems
            );
        }
        needs.expansions_written = expansions_ok;
    }

    if (games == nullptr) {
        if (!needs.named_base.empty())
            needs.supported_games = {needs.named_base};
        else
            needs.supported_games = omitted_games(when_omitted, false);
    } else if (games_ok) {
        needs.supported_games = std::move(written_games);
    }
    if (expansions_ok)
        needs.required_expansions = std::move(written_expansions);

    if (games != nullptr && games_ok && !needs.named_base.empty() &&
        !shares_title(needs.named_base, needs.supported_games)) {
        const TextPosition position = base != nullptr ? base->position : TextPosition{};
        add_problem(
            problems,
            position,
            "requires.base",
            "requires.base '" + needs.requires_base + "' is " + english_name(needs.named_base) +
                "; supportedGames names " + english_list(needs.supported_games)
        );
    }

    if (!games_ok || !expansions_ok || needs.supported_games.empty())
        return;
    const std::vector<std::string>& games_held = needs.supported_games;
    for (std::size_t index = 0; index < needs.required_expansions.size(); ++index) {
        const std::string& id = needs.required_expansions[index];
        const Entry* entry = find_entry_id(id);
        if (entry != nullptr && extends_supported(*entry, games_held))
            continue;
        const std::string path = std::string{expansions_key} + "[" + std::to_string(index) + "]";
        const TextPosition position = expansions != nullptr ? expansions->position : TextPosition{};
        std::string message =
            path + ": '" + id + "' (" + english_name(id) + ") extends none of the supported games";
        if (entry != nullptr) {
            std::vector<std::string> extended;
            for (const std::string_view game : entry->extends) {
                if (!game.empty())
                    extended.emplace_back(game);
            }
            message += "; it extends " + english_list(extended) + ", and the supported games are " +
                       english_list(games_held);
        }
        add_problem(problems, position, path, std::move(message));
    }
}

bool known_requires_base(std::string_view text) noexcept {
    return !bundle_for_base_text(text).empty();
}

std::string
package_game_refusal(std::span<const std::string> supported_games, std::string_view playing_id) {
    const std::string_view playing = title_of(playing_id);
    if (playing.empty())
        return {};
    std::vector<std::string> games;
    if (supported_games.empty())
        games.emplace_back("totala");
    else
        games.assign(supported_games.begin(), supported_games.end());
    if (shares_title(playing_id, games))
        return {};
    return "this package is for " + english_list(games) + "; this game is " +
           english_name(playing_id);
}

} // namespace oa::formats::content_needs
