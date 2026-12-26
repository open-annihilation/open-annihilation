// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Settings' Game Content says of a bundle the player's copy does not
// hold: "Installed · not checked" when the game plays it from the folder it was
// found in, and "Not added" when no folder has it. The page also names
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
        OA_CHECK(said(kingdoms, content) == "Not added");
        OA_CHECK(said(plague, content) == "Not added");
        found.kingdoms = root / "base";
        OA_CHECK(said(kingdoms, content) == "Installed · not checked");
        OA_CHECK(said(plague, content) == "Not added");
        for (const char* folder : {"beside", "below"}) {
            found.kingdoms = root / folder;
            OA_CHECK(said(kingdoms, content) == "Installed · not checked");
            OA_CHECK(said(plague, content) == "Installed · not checked");
        }
        // Total Annihilation's page answers for each game by itself.
        const auto every = managed_content(player, options);
        // The War Room fetches its own package. Neither page has a copy of it to add.
        OA_CHECK(said("kingdoms-boneyards", content) == "not listed");
        OA_CHECK(said("kingdoms-boneyards", every) == "not listed");
        OA_CHECK(said(kingdoms, every) == "Installed · not checked");
        OA_CHECK(said("totala", every) == "Not added");
    }
    // Without a shell there is only the copy to go by.
    oa::ui::game_switch::set_switch_hooks({});
    OA_CHECK(
        said(kingdoms, managed_content_of(GameId::kingdoms, root / "player", options)) ==
        "Not added"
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

/// Check again says beside its button what it found, at once where there is no
/// copy to read, and a check nobody asked for says nothing there.
void check_again_says_what_it_found() {
    const fs::path root = oa::test::make_scratch_directory("game-content-check-again");
    fs::create_directories(root / "player");
    const Options options;
    Found found;
    bind(found);
    settings::Dialog without;
    const auto none = managed_content(fs::path{}, options);
    fill_game_content(without, none);
    OA_CHECK(without.game_content_result.empty());
    take_game_content_request(without, settings::DialogAction::check_content, nullptr, none);
    OA_CHECK(without.game_content_result.starts_with("OA has no copy of its own to check."));

    settings::Dialog dialog;
    const auto content = managed_content(root / "player", options);
    fill_game_content(dialog, content);
    const auto checked = [&dialog] {
        std::optional<ContentCheck> check;
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{20};
        while (!check && std::chrono::steady_clock::now() < until) {
            (void)refresh_game_content_rows(dialog, check);
            std::this_thread::sleep_for(std::chrono::milliseconds{2});
        }
        OA_CHECK(check.has_value());
    };
    checked();
    OA_CHECK(dialog.game_content_result.empty());
    take_game_content_request(dialog, settings::DialogAction::check_content, nullptr, content);
    OA_CHECK(dialog.game_content_result.empty());
    checked();
    OA_CHECK(!dialog.game_content_result.empty());

    // Files that differ need no other copy once their repair waits for the game to close.
    ContentRecord record;
    record.bundle_id = "totala";
    record.files.push_back({.copy_name = "rev31.gp3", .size = 1});
    const auto& totala = *oa::data::content_bundles::find_bundle("totala");
    const auto put_record = [&](const fs::path& user) {
        const fs::path folder = bundle_folder(user, totala);
        fs::create_directories(folder);
        OA_CHECK(write_content_record(folder / std::string(content_record_name), record, nullptr));
    };
    const auto ask = [&] {
        take_game_content_request(dialog, settings::DialogAction::check_content, nullptr, content);
        checked();
        return dialog.game_content_result;
    };
    put_record(root / "player");
    OA_CHECK(ask() == "Checked. Some files differ; copy them again.");
    put_record(root / "player" / std::string(waiting_content_folder));
    OA_CHECK(ask() == "Restart the game to finish the repair.");
    finish_game_content();
    oa::ui::game_switch::set_switch_hooks({});
    fs::remove_all(root);
}

} // namespace

int main() {
    check_again_says_what_it_found();
    the_copy_names_the_place_it_opens();
    a_bundle_the_game_plays_is_installed();
    the_page_names_the_folder_in_play();
    return oa::test::check_exit_status();
}
