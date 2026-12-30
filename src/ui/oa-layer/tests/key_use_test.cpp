// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// USE on a key layout and its Undo, over a made-up game that keeps its
// preferences and settings in memory and its Keys folder in a scratch one:
// the shared choice and a mod's own, the changes kept on top, the helpers,
// the run's latches, and a game that names none. No object of a game's
// runtime is linked.

#include "oa/data/key_library/library.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/key_bindings/loader.hpp"
#include "oa/ui/key_bindings/resolver.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/oa_layer/key_use.hpp"

#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace key_library = oa::data::key_library;
namespace keys = oa::ui::key_bindings;
namespace layer = oa::ui::oa_layer;
namespace library = oa::ui::library;
namespace settings = oa::ui::engine_settings;

const std::string shared_choice(keys::layout_preference);
const std::string mod_choice = shared_choice + ".tak-ridge";

/// A layout for the Keys folder, which moves Stop.
///
/// @param id its id
/// @param chord the key Stop moves to
/// @return its manifest's text
std::string layout_text(std::string_view id, std::string_view chord) {
    return "oakeys: 1\nid: " + std::string(id) + "\nname: \"" + std::string(id) +
           "\"\nversion: \"1.0\"\nauthor: {name: \"Open Annihilation\"}\n"
           "description: \"Stop on another key.\"\ntags: [mouse]\nbase: oa-default\n"
           "bindings:\n  order.stop: [\"" +
           std::string(chord) + "\"]\n";
}

/// The made-up game.
struct Game {
    fs::path keys_folder{oa::test::make_scratch_directory("key-use")};
    std::map<std::string, std::string> preferences{};
    settings::EngineSettings in_effect{};
    keys::KeyResolver resolver{};
    int saves{};
    std::vector<std::string> shown{}; ///< each layout shown: the mod and its choice

    Game() {
        put("ridge-keys", "ridge-keys", "N");
        put("own-oa-default", "own-oa-default", "J");
        load();
    }

    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    ~Game() {
        std::error_code ignored;
        fs::remove_all(keys_folder, ignored);
    }

    /// Writes one layout into the Keys folder.
    void put(std::string_view folder, std::string_view id, std::string_view chord) const {
        fs::create_directories(keys_folder / folder);
        std::ofstream(keys_folder / folder / "oakeys.yaml", std::ios::binary)
            << layout_text(id, chord);
    }

    /// Loads the layout the preferences name.
    void load() {
        const auto listing = key_library::list_installed(keys_folder);
        keys::LoadInput input;
        input.listing = &listing;
        input.preferred = preferences[shared_choice];
        if (input.preferred.empty())
            preferences.erase(shared_choice);
        if (const auto own = preferences.find(mod_choice); own != preferences.end())
            input.preferred_for_mod = own->second;
        resolver.set_layouts(keys::load_key_bindings(input));
        const auto keyboard = keys::KeyboardMap::us();
        keys::ResolverFacts facts;
        facts.keyboard = &keyboard;
        (void)resolver.update(facts);
    }

    /// Returns the record USE reaches the game by.
    layer::KeyEditorHost host() {
        layer::KeyEditorHost made;
        made.context = this;
        made.engine.context = this;
        made.engine.preferences = [](void* context) { return &of(context).preferences; };
        made.engine.settings_in_effect = [](void* context) -> const settings::EngineSettings* {
            return &of(context).in_effect;
        };
        made.resolver = [](void* context) { return &of(context).resolver; };
        made.keys_folder = [](void* context) { return of(context).keys_folder; };
        made.save_preferences = [](void* context, bool changed) {
            OA_CHECK(changed);
            ++of(context).saves;
        };
        made.change_settings = [](void* context, const settings::EngineSettings& chosen) {
            of(context).in_effect = chosen;
            return std::optional<std::string>{};
        };
        made.show_layout = [](void* context, std::string_view mod, std::string_view for_mod) {
            of(context).shown.push_back(std::string(mod) + "=" + std::string(for_mod));
        };
        made.reload_keys = [](void* context) { of(context).load(); };
        return made;
    }

    static Game& of(void* context) { return *static_cast<Game*>(context); }

    [[nodiscard]] std::optional<std::string> choice(const std::string& name) const {
        const auto found = preferences.find(name);
        return found == preferences.end() ? std::nullopt : std::optional{found->second};
    }

    [[nodiscard]] bool has(std::string_view folder) const {
        return fs::exists(keys_folder / folder / "oakeys.yaml");
    }
};

/// USE's answer for a layout.
///
/// @param key the layout's key
/// @param keep Keep is marked
/// @param for_mod only with the mod
/// @return the answer
library::KeyUseResult answer(std::string key, bool keep, bool for_mod = false) {
    library::KeyUseResult used;
    used.layout = {{}, library::Kind::key_layout, std::move(key)};
    used.keep = keep;
    used.for_mod = for_mod;
    return used;
}

/// USE writes the shared choice, copies the changes on top and loads the
/// layout. Undo takes all of it back.
void use_for_every_game() {
    Game game;
    const auto host = game.host();
    const auto undo = layer::apply_key_use(host, answer("ridge-keys", true), {}, {});
    OA_CHECK(undo.applied && undo.created_own == "ridge-keys");
    OA_CHECK(game.choice(shared_choice) == "ridge-keys" && game.preferences.size() == 1);
    OA_CHECK(game.resolver.layout_id() == "ridge-keys" && game.resolver.own() != nullptr);
    OA_CHECK(game.has("own-ridge-keys") && game.has("own-oa-default"));
    OA_CHECK(game.saves == 1 && game.shown == std::vector<std::string>{"=same"});

    layer::undo_key_use(host, undo);
    OA_CHECK(game.preferences.empty() && game.saves == 2);
    OA_CHECK(game.resolver.layout_id() == keys::builtin_layout_id);
    OA_CHECK(!game.has("own-ridge-keys") && game.has("own-oa-default"));
}

/// Start clean copies nothing. A layout with changes of its own keeps them,
/// and Undo leaves them there.
void own_changes_are_never_written_over() {
    Game game;
    const auto host = game.host();
    auto undo = layer::apply_key_use(host, answer("ridge-keys", false), {}, {});
    OA_CHECK(undo.created_own.empty() && !game.has("own-ridge-keys"));
    layer::undo_key_use(host, undo);

    game.put("own-ridge-keys", "own-ridge-keys", "K");
    undo = layer::apply_key_use(host, answer("ridge-keys", true), {}, {});
    OA_CHECK(undo.created_own.empty());
    layer::undo_key_use(host, undo);
    const auto listing = key_library::list_installed(game.keys_folder);
    const auto* kept = key_library::find_own(listing, "ridge-keys");
    OA_CHECK(
        kept != nullptr && kept->manifest.bindings.size() == 1 &&
        kept->manifest.bindings[0].chords[0].text == "K"
    );
}

/// Only with the mod writes the mod's own choice. Every game takes that
/// choice away, which would still win, and Undo brings it back.
void use_with_a_mod() {
    Game game;
    const auto host = game.host();
    (void)layer::apply_key_use(host, answer("ridge-keys", false, true), {}, "tak-ridge");
    OA_CHECK(game.choice(mod_choice) == "ridge-keys" && !game.choice(shared_choice));
    OA_CHECK(game.resolver.layout_id() == "ridge-keys");
    OA_CHECK(game.shown.back() == "tak-ridge=ridge-keys");

    library::KeyUseResult built_in = answer({}, false);
    built_in.layout = library::built_in_layout_id();
    const auto undo = layer::apply_key_use(host, built_in, {}, "tak-ridge");
    OA_CHECK(!game.choice(mod_choice));
    OA_CHECK(game.choice(shared_choice) == std::string(keys::builtin_layout_id));
    OA_CHECK(game.resolver.layout_id() == keys::builtin_layout_id);
    OA_CHECK(game.shown.back() == "tak-ridge=same");
    layer::undo_key_use(host, undo);
    OA_CHECK(game.choice(mod_choice) == "ridge-keys" && !game.choice(shared_choice));
    OA_CHECK(game.resolver.layout_id() == "ridge-keys");
    OA_CHECK(game.shown.back() == "tak-ridge=ridge-keys");
}

/// A helper left on changes its setting, one left off changes none, and a
/// latch goes to a game that takes the run's lists.
void helpers_are_switched_on() {
    Game game;
    auto host = game.host();
    library::KeyUse question;
    const auto add = [&](std::string token, bool on) {
        library::KeyHelperSwitch one;
        one.token = std::move(token);
        one.on = on;
        question.helpers.push_back(std::move(one));
    };
    add("sticky-modifiers", true);
    add("edge-scroll:off", true);
    add("pointer-keys", false);
    add("toggle:queue.hold", true);
    static std::vector<std::vector<std::string>> latched;
    host.load_keys = [](void* context,
                        const std::vector<std::string>& toggle,
                        const std::optional<std::vector<std::string>>& hold) {
        Game::of(context).load();
        OA_CHECK(!hold);
        latched.push_back(toggle);
    };
    game.in_effect.left_click_orders = true;
    const auto undo = layer::apply_key_use(host, answer("ridge-keys", false), question, {});
    OA_CHECK(undo.settings_changed && game.in_effect.left_click_orders);
    OA_CHECK(game.in_effect.sticky_modifiers && !game.in_effect.edge_scroll);
    OA_CHECK(!game.in_effect.pointer_keys);
    layer::undo_key_use(host, undo);
    OA_CHECK(!game.in_effect.sticky_modifiers && game.in_effect.edge_scroll);
    OA_CHECK(latched.size() == 2 && latched[0] == std::vector<std::string>{"queue.hold"});
    OA_CHECK(latched.size() == 2 && latched[1].empty());
}

/// The notice names the layout and where it is used, and offers Undo.
void the_notice_names_the_layout() {
    library::Library shown;
    library::Installed one;
    one.kind = library::Kind::key_layout;
    one.key = "ridge-keys";
    one.name = "Ridge keys";
    one.keys.emplace();
    library::Inputs inputs;
    inputs.installed.push_back(std::move(one));
    library::refresh(shown, std::move(inputs));
    const auto told = layer::key_use_notice(shown, answer("ridge-keys", false));
    OA_CHECK(told.paragraphs.size() == 1);
    OA_CHECK(told.paragraphs[0].text == "Using Ridge keys for every game.");
    OA_CHECK(told.buttons.size() == 2 && told.buttons[layer::key_use_undo_button].id == "undo");
}

} // namespace

int main() {
    use_for_every_game();
    own_changes_are_never_written_over();
    use_with_a_mod();
    helpers_are_switched_on();
    the_notice_names_the_layout();
    return oa::test::check_exit_status();
}
