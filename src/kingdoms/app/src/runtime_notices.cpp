// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The notices the menu shows about the installation: a missing expansion,
// the Iron Plague notice, and messages in the game's own message box.

#include "runtime_calls.hpp"

#include "oa/platform/game_installs.hpp"

namespace oa::kingdoms::app {

namespace runtime_calls {

void installation_notices(Runtime& runtime, std::string_view found_from) {
    namespace prefs = oa::platform::preferences;
    const auto& request = runtime.services.request;
    runtime.missing_expansion = false;
    const bool discovered = !found_from.empty();
    const bool missing = !runtime.oa_screens->details.expansion;
    if (!discovered && (!missing || !request.profile))
        return;
    const auto place = std::filesystem::absolute(runtime.folder).lexically_normal();
    const auto folder = oa::platform::path_to_utf8(place);
    auto values = request.profile ? prefs::load(*request.profile) : prefs::Values{};
    if (discovered) {
        values[std::string(oa::platform::kingdoms().install_folder_preference)] = folder;
        runtime.oa_screens->notice(
            "oa_box_found_install",
            "Game folder found",
            oa::platform::game_installs::found_install_notice(
                oa::platform::kingdoms(), found_from, place
            ),
            true
        );
        runtime.missing_expansion = missing;
    } else {
        namespace sha = oa::base::sha256;
        const auto digest = sha::to_hex(
            sha::digest_of({reinterpret_cast<const uint8_t*>(folder.data()), folder.size()})
        );
        const auto key = "open-annihilation.kingdoms.expansion-notice." +
                         std::string(digest.begin(), digest.end());
        if (!values.emplace(key, "1").second)
            return;
        runtime.oa_screens->notice(
            "oa_box_iron_plague_missing",
            "The Iron Plague is not installed",
            "Creon, the Iron Plague campaign and its maps are unavailable. You cannot join games "
            "that allow Creon."
        );
    }
    if (!request.profile)
        return;
    try {
        prefs::save(*request.profile, values);
    } catch (const std::exception& failure) {
        // The next start shows the notice again.
        write_problem(
            std::string("open-annihilation: the notice was not recorded: ") + failure.what()
        );
    }
}

bool rest_screen(Runtime& runtime) {
    if (runtime.showing_battle || runtime.paused || !runtime.menu)
        return true;
    if (runtime.room_open())
        runtime.menu->rest();
    else
        runtime.menu->cover();
    return compose_menu(runtime);
}

bool show_message(Runtime& runtime, const ui::screens_dialogs::Request& request) {
    auto& dialog = runtime.message_box;
    runtime.asked_player.reset();
    dialog.display.focus = runtime.menu->focus();
    runtime.problem =
        dialog.open(*runtime.store, request, runtime.composed->width(), runtime.composed->height());
    if (!runtime.problem.empty())
        return false;
    if (dialog.root.children.empty())
        return true;
    if (!rest_screen(runtime))
        return false;
    const MenuEvent pointer{
        MenuEvent::Kind::move, runtime.menu->pointer_x(), runtime.menu->pointer_y()
    };
    auto beneath = open_sounds(runtime);
    runtime.requester = std::move(runtime.menu);
    runtime.requester_background = std::move(runtime.behind_dialog);
    runtime.behind_dialog = std::move(runtime.composed);
    runtime.menu = std::make_unique<MenuInput>(dialog, runtime.requester.get());
    runtime.menu->stand_over(std::move(beneath));
    runtime.menu->arrive(pointer.x, pointer.y);
    if (!compose_menu(runtime))
        return false;
    runtime.pending.push_back("Message box " + request.name);
    return true;
}

void drop_message(Runtime& runtime) {
    if (!runtime.requester || !runtime.behind_dialog)
        return;
    const int32_t x = runtime.menu->pointer_x(), y = runtime.menu->pointer_y();
    // The message's menu goes first: it gives the focus back as it goes.
    runtime.menu = std::move(runtime.requester);
    runtime.composed = std::move(runtime.behind_dialog);
    runtime.behind_dialog = std::exchange(runtime.requester_background, std::nullopt);
    if (runtime.room_open() && !runtime.skirmish) {
        runtime.menu->wake_caret();
        (void)compose_menu(runtime);
    }
    // A message straight over a battle kept the battle's own menu.
    if (runtime.paused && runtime.paused->menu == runtime.menu) {
        const auto paused = std::move(runtime.paused);
        paused->restore(runtime);
        // The pointer stays where the message was answered.
        runtime.battle_x = x;
        runtime.battle_y = y;
    }
}

bool iron_plague_installed(const Runtime& runtime) {
    return runtime.store != nullptr &&
           campaign::expansion_installed(
               *runtime.store, runtime.options.flag("", "PretendNoExpansion", false)
           );
}

void maybe_iron_plague_notice(Runtime& runtime) {
    // This launch presses Play the Adventure itself. The notice would take that press.
    if (runtime.campaign_walk)
        return;
    // The demo is its own product. It has no Iron Plague to be missing.
    if (runtime.demo)
        return;
    // Without the Book of Darien this is not a campaign folder missing the expansion.
    if (!runtime.store->read_if_present("camps/book of darien.tdf"))
        return;
    const bool missing = !iron_plague_installed(runtime);
    const auto remembered = runtime.options.text("", "IronPlagueNoticeFolder").value_or("");
    if (!missing || remembered == oa::platform::path_to_utf8(runtime.folder))
        return;
    runtime.oa_screens->show_iron_plague_notice();
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
