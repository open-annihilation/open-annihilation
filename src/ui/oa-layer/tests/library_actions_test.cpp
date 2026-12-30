// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library's shared actions over a made-up game that keeps its queue and
// its questions in memory: GET, GET WITH in order and stopped by a refusal,
// UPDATE with and without its question, a game that refuses an update,
// UPDATE ALL, USE on a key layout and its Undo, and a game with no queue. No
// object of a game's runtime is linked.

#include "oa/test/check.hpp"
#include "oa/ui/key_bindings/loader.hpp"
#include "oa/ui/key_bindings/resolver.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/use_question.hpp"
#include "oa/ui/oa_layer/key_editor_screen.hpp"
#include "oa/ui/oa_layer/key_use.hpp"
#include "oa/ui/oa_layer/library_actions.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace content = oa::app::content;
namespace keys = oa::ui::key_bindings;
namespace kit = oa::ui::kit;
namespace layer = oa::ui::oa_layer;
namespace library = oa::ui::library;
using library::Action;
using library::Kind;
using Texts = std::vector<std::string>;

/// The made-up game: a registry that ships with it and one the player added,
/// a mutator that needs another, and a mod of each registry with an update
/// that changes the rules.
struct Game {
    layer::LibraryHost host{};
    Texts queued{};     ///< each package queued, an update's with a "+"
    Texts told{};       ///< each reason told, one told over its question with a "?"
    Texts updated{};    ///< each entry whose queued update was passed on
    std::string full{}; ///< the package the queue refuses
    bool keep_open{};   ///< a refusal keeps its question open
    bool playing{};     ///< the game refuses every update
    int rebuilds{};     ///< how often the Library's model was built again
    std::map<std::string, std::string> preferences{};
    keys::KeyResolver resolver{};
    std::optional<kit::Question> asked{};
    std::function<bool(int32_t)> answer{};

    Game() {
        library::Inputs inputs;
        for (const std::string_view id : {"core", "extra"}) {
            library::Registry registry;
            registry.id = registry.name = std::string(id);
            registry.built_in = id == "core";
            inputs.registries.push_back(std::move(registry));
            library::Installed mod;
            mod.registry = std::string(id);
            mod.key = mod.name = std::string(id) + "-mod";
            mod.version = "1";
            mod.revision = mod.release = 1;
            library::UpdateNote update;
            update.registry = mod.registry;
            update.key = mod.key;
            update.to_version = "2";
            update.to_revision = update.to_release = 2;
            update.rules = library::UpdateNote::Rules::changes;
            inputs.installed.push_back(std::move(mod));
            inputs.updates.push_back(std::move(update));
        }
        for (const std::string_view key : {"wall", "keep"}) {
            library::Listing listing;
            listing.registry = "core";
            listing.kind = Kind::mutator;
            listing.key = listing.name = std::string(key);
            listing.version = "1";
            listing.release = 1;
            listing.mutator.emplace();
            if (key == "keep")
                listing.mutator->needs = {{"wall", "", "wall"}};
            inputs.listings.push_back(std::move(listing));
        }
        library::Installed layout;
        layout.kind = Kind::key_layout;
        layout.key = layout.name = "ridge-keys";
        layout.keys.emplace();
        inputs.installed.push_back(std::move(layout));
        library::refresh(host.model, std::move(inputs));
        // Not what the hooks are called with: each callback has its own.
        host.context = &rebuilds;
        host.rebuild = [](void* context, layer::LibraryHost&) { ++*static_cast<int*>(context); };

        layer::LibraryHooks& hooks = host.hooks;
        hooks.context = this;
        hooks.ask =
            [](void* context, kit::Question question, std::function<bool(int32_t)> answered) {
                of(context).asked = std::move(question);
                of(context).answer = std::move(answered);
            };
        hooks.queue = [](void* context,
                         const library::EntryId& entry,
                         content::DownloadReason reason,
                         std::string& why) {
            Game& game = of(context);
            if (entry.key == game.full) {
                why = "full";
                return false;
            }
            const bool update = reason == content::DownloadReason::update;
            game.queued.push_back(entry.key + (update ? "+" : ""));
            return true;
        };
        hooks.not_queued = [](void* context, std::string_view why, bool question) {
            of(context).told.push_back(std::string(why) + (question ? "?" : ""));
            return of(context).keep_open;
        };
        hooks.update_refusal = [](void* context, const library::Entry&) {
            std::optional<kit::Question> refusal;
            if (of(context).playing)
                refusal.emplace().title = "refused";
            return refusal;
        };
        hooks.update_queued = [](void* context, const library::Entry& entry) {
            of(context).updated.push_back(entry.id.key);
        };
        hooks.keys = [](void* context) {
            layer::KeyEditorHost made;
            made.context = made.engine.context = context;
            made.engine.preferences = [](void* game) { return &of(game).preferences; };
            made.resolver = [](void* game) { return &of(game).resolver; };
            made.keys_folder = [](void*) { return std::filesystem::path{}; };
            return made;
        };
    }

    static Game& of(void* context) { return *static_cast<Game*>(context); }

    /// Presses an action on an entry.
    bool press(Action action, std::string registry = {}, Kind kind = {}, std::string key = {}) {
        library::ScreenResult result;
        result.action = action;
        result.entry = {std::move(registry), kind, std::move(key)};
        return layer::act_on_library(host, result);
    }

    /// Presses the question's main button, or its Cancel.
    ///
    /// @return true when the question closes
    bool press_answer(bool main = true) {
        OA_CHECK(asked.has_value() && answer);
        return !asked || !answer || answer(main ? asked->primary_button : asked->cancel_button);
    }
};

/// GET queues at once, and a refusal is told.
void get() {
    Game game;
    OA_CHECK(game.press(Action::get, "core", Kind::mutator, "wall"));
    game.full = "wall";
    OA_CHECK(game.press(Action::get, "core", Kind::mutator, "wall"));
    OA_CHECK(game.press(Action::get, "core", Kind::mutator, "gone"));
    OA_CHECK(game.queued == Texts{"wall"} && game.told == Texts{"full"} && !game.asked);
}

/// GET WITH queues nothing before its answer, then what is needed first. A
/// refusal ends it, and the game says whether the question stays.
void get_with() {
    Game game;
    OA_CHECK(game.press(Action::get_with, "core", Kind::mutator, "keep"));
    OA_CHECK(game.press_answer(false) && game.queued.empty());
    OA_CHECK(game.press_answer() && (game.queued == Texts{"wall", "keep"}));
    game.full = "keep";
    OA_CHECK(game.press_answer());
    game.keep_open = true;
    OA_CHECK(!game.press_answer());
    OA_CHECK((game.told == Texts{"full?", "full?"}));
    game.asked.reset();
    OA_CHECK(game.press(Action::get_with, "core", Kind::mutator, "wall") && !game.asked);
}

/// UPDATE of the added registry's mod asks, and only its main button queues.
/// The details page goes back to the list where the game wants it.
void update() {
    Game game;
    OA_CHECK(game.press(Action::update, "core", Kind::mod, "core-mod") && !game.asked);
    game.host.state.details_page = true;
    OA_CHECK(game.press(Action::update, "extra", Kind::mod, "extra-mod"));
    OA_CHECK(game.press_answer(false) && game.queued == Texts{"core-mod+"});
    OA_CHECK(game.press_answer() && game.host.state.details_page);
    game.host.hooks.update_leaves_details = true;
    OA_CHECK(game.press_answer() && !game.host.state.details_page);
    OA_CHECK((game.queued == Texts{"core-mod+", "extra-mod+", "extra-mod+"}));
    OA_CHECK((game.updated == Texts{"core-mod", "extra-mod", "extra-mod"}));
    game.playing = true;
    OA_CHECK(game.press_answer() && game.asked && game.asked->title == "refused");
    OA_CHECK(!game.answer && game.queued.size() == 3);
}

/// UPDATE ALL starts what asks nothing and asks once about the rest.
void update_all() {
    Game game;
    OA_CHECK(game.press(Action::update_all) && game.queued == Texts{"core-mod+"});
    OA_CHECK(game.press_answer() && (game.queued == Texts{"core-mod+", "extra-mod+"}));
}

/// USE stores the layout, closes its question, builds the Library again and
/// tells of it. Undo puts the choice back and builds it once more; OK does
/// not. A game without keys leaves the question open.
void use_layout() {
    Game game;
    const std::string choice(keys::layout_preference);
    const library::Entry* layout =
        library::find_entry(game.host.model, {{}, Kind::key_layout, "ridge-keys"});
    OA_CHECK(layout != nullptr);
    if (layout == nullptr)
        return;
    OA_CHECK(game.press(Action::use_layout) && !game.asked && game.rebuilds == 0);
    library::open_key_use(game.host.model, *layout);
    OA_CHECK(game.press(Action::use_layout) && !game.host.model.key_use.open);
    OA_CHECK(game.preferences[choice] == "ridge-keys" && game.rebuilds == 1);
    OA_CHECK(game.press_answer() && game.rebuilds == 1 && game.preferences.size() == 1);
    OA_CHECK(game.answer && game.answer(layer::key_use_undo_button));
    OA_CHECK(game.preferences.empty() && game.rebuilds == 2);

    game.asked.reset();
    game.host.hooks.keys = nullptr;
    library::open_key_use(game.host.model, *layout);
    OA_CHECK(game.press(Action::use_layout) && game.host.model.key_use.open && !game.asked);
}

/// Another action, and a download in a game with no queue, are left to the game.
void left_to_the_game() {
    Game game;
    OA_CHECK(!game.press(Action::roll_back, "core", Kind::mod, "core-mod"));
    game.host.hooks.queue = nullptr;
    OA_CHECK(!game.press(Action::get, "core", Kind::mutator, "wall"));
}

} // namespace

int main() {
    get();
    get_with();
    update();
    update_all();
    use_layout();
    left_to_the_game();
    return oa::test::check_exit_status();
}
