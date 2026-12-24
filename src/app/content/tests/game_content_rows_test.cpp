// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Settings' Game Content says of a bundle the player's copy does not
// hold: "Installed" when the game plays it from the folder it was found in, as
// the Library says, and "not added" when no folder has it. The page also names
// the folder the game in play reads, the demo's while the demo is played.
#include "game_content_rows.hpp"
#include "startup_stand_ins.hpp"

#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {

using namespace oa::app;
using Slot = oa::ui::library::GameSlot;
namespace fs = std::filesystem;
namespace bundles = oa::data::content_bundles;
namespace settings = oa::ui::engine_settings;

/// The folders a shell found the games in.
struct Found {
    fs::path kingdoms{};
    fs::path totala{};
    fs::path demo{};              ///< Total Annihilation's demo
    Slot playing{Slot::kingdoms}; ///< what runs
};

/// Binds a shell that found the games in some folders.
///
/// @param found the folders, which outlive the binding
void bind(Found& found) {
    oa::ui::game_switch::SwitchHooks hooks;
    hooks.context = &found;
    hooks.installed = [](void* context, Slot slot) {
        const auto& places = *static_cast<const Found*>(context);
        if (slot == Slot::kingdoms)
            return places.kingdoms;
        if (slot == Slot::totala_demo)
            return places.demo;
        return slot == Slot::totala ? places.totala : fs::path{};
    };
    hooks.read = [](void* context) {
        oa::ui::library::Games games;
        const Slot playing = static_cast<const Found*>(context)->playing;
        games.rows[static_cast<std::size_t>(playing)].playing = true;
        return games;
    };
    oa::ui::game_switch::set_switch_hooks(hooks);
}

/// Puts a bundle's files in a folder, under the names an installation has.
///
/// @param id the bundle
/// @param folder the folder
void install(std::string_view id, const fs::path& folder) {
    fs::create_directories(folder);
    const bundles::Bundle* bundle = bundles::find_bundle(id);
    OA_CHECK(bundle != nullptr);
    if (bundle == nullptr)
        return;
    for (const auto& file : bundle->files) {
        const std::string_view name =
            file.source_names.empty() ? file.copy_name : file.source_names.front();
        std::ofstream(folder / name.substr(name.find_last_of("/\\") + 1)) << "file";
    }
}

/// What Game Content says of a bundle, once the copy has been checked.
///
/// @param id the bundle
/// @param content what the page lists
/// @return the row's words
std::string said(std::string_view id, const ManagedContent& content) {
    settings::Dialog dialog;
    fill_game_content(dialog, content);
    std::optional<ContentCheck> checked;
    if (!content.folder.empty()) {
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{20};
        while (!checked && std::chrono::steady_clock::now() < until) {
            (void)refresh_game_content_rows(dialog, checked);
            std::this_thread::sleep_for(std::chrono::milliseconds{2});
        }
        OA_CHECK(checked.has_value());
    }
    finish_game_content();
    for (const auto& row : dialog.game_content)
        if (row.id == id)
            return row.check;
    return "not listed";
}

/// The same words before a copy exists and after an empty copy was checked,
/// with the expansion's archives in the game's folder or one below it.
void a_bundle_the_game_plays_is_installed() {
    const std::string_view kingdoms = oa::platform::kingdoms().id;
    const std::string_view plague = oa::platform::kingdoms().expansions[0].id;
    const fs::path root = oa::test::make_scratch_directory("game-content-rows");
    fs::create_directories(root / "player");
    install(kingdoms, root / "base");
    install(kingdoms, root / "beside");
    install(plague, root / "beside");
    install(kingdoms, root / "below");
    install(plague, root / "below" / "Expansion");
    const Options options;
    Found found;
    bind(found);
    for (const fs::path& player : {fs::path{}, root / "player"}) {
        const auto content = managed_content_of(GameId::kingdoms, player, options);
        found.kingdoms.clear();
        OA_CHECK(said(kingdoms, content) == "not added");
        OA_CHECK(said(plague, content) == "not added");
        found.kingdoms = root / "base";
        OA_CHECK(said(kingdoms, content) == "Installed");
        OA_CHECK(said(plague, content) == "not added");
        for (const char* folder : {"beside", "below"}) {
            found.kingdoms = root / folder;
            OA_CHECK(said(kingdoms, content) == "Installed");
            OA_CHECK(said(plague, content) == "Installed");
        }
        // Total Annihilation's page answers for each game by itself.
        const auto every = managed_content(player, options);
        OA_CHECK(said(kingdoms, every) == "Installed");
        OA_CHECK(said("totala", every) == "not added");
    }
    // Without a shell there is only the copy to go by.
    oa::ui::game_switch::set_switch_hooks({});
    OA_CHECK(
        said(kingdoms, managed_content_of(GameId::kingdoms, root / "player", options)) ==
        "not added"
    );
    fs::remove_all(root);
}

/// The page names the folder the game in play was found in, and says whether
/// it is the player's own copy.
void the_page_names_the_folder_in_play() {
    const fs::path root =
        fs::weakly_canonical(oa::test::make_scratch_directory("game-content-folder"));
    const fs::path player = root / "player";
    const Options options;
    const auto content = managed_content_of(GameId::totala, player, options);
    OA_CHECK(!content.folder.empty());
    const fs::path copy = content.folder / "totala";
    for (const fs::path& folder : {root / "full", root / "demo", copy})
        fs::create_directories(folder);
    Found found;
    found.totala = root / "full";
    found.demo = root / "demo";
    bind(found);
    const auto named = [&content](const fs::path& folder, bool own) {
        settings::Dialog dialog;
        fill_game_content(dialog, content);
        finish_game_content();
        OA_CHECK(dialog.game_content_folder == oa::platform::path_to_utf8(folder));
        OA_CHECK(dialog.game_content_own_copy == own);
    };
    found.playing = Slot::totala;
    named(root / "full", false);
    // The demo runs with the full game installed beside it.
    found.playing = Slot::totala_demo;
    named(root / "demo", false);
    found.playing = Slot::totala;
    found.totala = copy;
    named(copy, true);
    oa::ui::game_switch::set_switch_hooks({});
    fs::remove_all(root);
}

/// The first part offers Cancel while the place opens. A byte count waits
/// until the copy can say how many bytes it has to copy.
void the_copy_names_the_place_it_opens() {
    namespace first_run = oa::ui::first_run;
    settings::Dialog dialog;
    std::vector<settings::GameContentRow> before(2);
    before[0].id = "totala";
    before[1].id = "music";
    first_run::CopyView view;
    view.from = "totala.dmg";
    view.running = true;
    view.opening = true;
    view.bundles.resize(2);
    view.bundles[0].id = "totala";
    view.bundles[1].id = "music";
    paint_game_content_copy(dialog, view, before);
    const auto& rows = dialog.game_content;
    OA_CHECK(rows.size() == 2);
    if (rows.size() != 2)
        return;
    OA_CHECK(rows[0].copying && !rows[1].copying);
    OA_CHECK(rows[0].check == "Opening totala.dmg…");
    OA_CHECK(rows[0].bar_done == -1);

    view.opening = false;
    view.bundles[1].phase = first_run::CopyPhase::copying;
    paint_game_content_copy(dialog, view, before);
    OA_CHECK(!rows[0].copying && rows[1].copying);
    OA_CHECK(rows[1].check == "Opening totala.dmg…");
    OA_CHECK(rows[1].bar_done == -1);

    view.overall = "94.9 MB of 303 MB · 31%";
    view.done = 313;
    view.whole = 1000;
    paint_game_content_copy(dialog, view, before);
    OA_CHECK(rows[1].check == "94.9 MB of 303 MB · 31%");
    OA_CHECK(rows[1].bar_done == 313 && rows[1].bar_whole == 1000);
}

} // namespace

int main() {
    the_copy_names_the_place_it_opens();
    a_bundle_the_game_plays_is_installed();
    the_page_names_the_folder_in_play();
    return oa::test::check_exit_status();
}
