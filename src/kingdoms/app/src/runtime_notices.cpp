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
    const auto request = game_switch::current_request();
    runtime.missing_expansion = false;
    const bool discovered = !found_from.empty();
    const bool missing = !runtime.overlay.details.expansion;
    if (!discovered && (!missing || !request.profile))
        return;
    const auto place = std::filesystem::absolute(runtime.folder).lexically_normal();
    const auto folder = oa::platform::path_to_utf8(place);
    auto values = request.profile ? prefs::load(*request.profile) : prefs::Values{};
    if (discovered) {
        values[std::string(prefs::kingdoms_install_key)] = folder;
        runtime.overlay.notice(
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
        runtime.overlay.notice(
            "oa_box_iron_plague_missing",
            "The Iron Plague is not installed",
            "Creon, the Iron Plague campaign and its maps are unavailable. You cannot join games "
            "that allow Creon."
        );
    }
    if (request.profile)
        prefs::save(*request.profile, values);
}

bool show_message(Runtime& runtime, const ui::screens_dialogs::Request& request) {
    auto& dialog = runtime.message_box;
    dialog.display.focus = runtime.menu->focus();
    runtime.problem =
        dialog.open(*runtime.store, request, runtime.composed->width(), runtime.composed->height());
    if (!runtime.problem.empty())
        return false;
    if (dialog.root.children.empty())
        return true;
    const MenuEvent pointer{
        MenuEvent::Kind::move, runtime.menu->pointer_x(), runtime.menu->pointer_y()
    };
    runtime.requester = std::move(runtime.menu);
    runtime.behind_dialog = std::move(runtime.composed);
    runtime.menu = std::make_unique<MenuInput>(dialog, runtime.requester.get());
    runtime.menu->handle(pointer);
    if (!compose_menu(runtime))
        return false;
    runtime.pending.push_back("Message box " + request.name);
    return true;
}

void drop_message(Runtime& runtime) {
    if (!runtime.requester || !runtime.behind_dialog)
        return;
    // The message's menu goes first: it gives the focus back as it goes.
    runtime.menu = std::move(runtime.requester);
    runtime.composed = std::move(runtime.behind_dialog);
    runtime.behind_dialog.reset();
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
    const bool missing = !campaign::expansion_installed(
        *runtime.store, runtime.options.flag("", "PretendNoExpansion", false)
    );
    const auto remembered = runtime.options.text("", "IronPlagueNoticeFolder").value_or("");
    if (!missing || remembered == oa::platform::path_to_utf8(runtime.folder))
        return;
    runtime.overlay.show_iron_plague_notice();
    const auto origin = runtime.overlay.place();
    std::ostringstream origin_line;
    origin_line << "Notice origin " << origin.x << ' ' << origin.y;
    runtime.pending.push_back(origin_line.str());
    runtime.pending.emplace_back(
        runtime.overlay.notice_focus_shown() ? "Notice focus 1" : "Notice focus 0"
    );
    std::ostringstream screen_line;
    screen_line << "OA screen " << runtime.overlay.screen().id;
    runtime.pending.push_back(screen_line.str());
    for (const auto& control : runtime.overlay.controls().controls) {
        if (!control.text.empty())
            runtime.pending.push_back(control.text);
        if (control.name.ends_with(".ok")) {
            std::ostringstream ok_line;
            ok_line << "Notice ok " << (origin.x + control.rect.x) << ' '
                    << (origin.y + control.rect.y) << ' ' << control.rect.width << ' '
                    << control.rect.height;
            runtime.pending.push_back(ok_line.str());
        }
    }
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
