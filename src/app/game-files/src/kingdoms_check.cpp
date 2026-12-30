// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms Game files check reads the parts and their labels before copying.
#include "oa/app/game_files/kingdoms_check.hpp"
#include "oa/platform/system.hpp"

#include <algorithm>
#include <iostream>
#include <utility>

namespace oa::app {

namespace view = ui::game_files;

KingdomsCheck& kingdoms_check() {
    static KingdomsCheck check;
    return check;
}

GameFilesHooks KingdomsCheck::install(std::string source) {
    *this = {};
    first_package_ = oa::platform::environment_value("OA_KINGDOMS_CANCEL_PACKAGE").value_or("");
    source_ = std::move(source);
    GameFilesHooks hooks;
    hooks.context = this;
    hooks.capabilities = [](void*) {
        return static_cast<uint32_t>(GameFilesCapability::pick_folder) |
               static_cast<uint32_t>(GameFilesCapability::shared_documents);
    };
    hooks.show_picker = [](void* context, PickKind kind, PickerDone done, void* data) {
        const auto& check = *static_cast<KingdomsCheck*>(context);
        if (kind == PickKind::game_folder)
            done(
                data,
                {check.first_package_.empty() ? check.source_ : check.first_package_},
                false,
                nullptr
            );
        else
            done(data, {}, false, "expected the game folder picker");
    };
    return hooks;
}

view::ControlKind KingdomsCheck::next(
    const view::Model& model, const view::Layout& layout, std::size_t held, bool idle
) {
    using enum view::ControlKind;
    if (model.step == view::Step::problem) {
        failure_ = "Game files reported a problem: " + model.detail;
        return none;
    }
    if (expected_ == view::Step::looking) {
        if (model.step != expected_ || idle || held != 1) {
            failure_ = "the first package is not being checked";
            return none;
        }
        std::cout << "Kingdoms cancelling package: " << model.location << '\n';
        first_package_.clear();
        expected_ = view::Step::first_run;
        return cancel;
    }
    // The package hash and the copy both run off this thread. Keep polling until they finish.
    if (model.step == view::Step::looking || model.step == view::Step::copying) {
        if (idle)
            failure_ = model.step == view::Step::looking ? "the screen stopped polling the package"
                                                         : "the screen stopped polling the copy";
        return none;
    }
    if (model.step != expected_) {
        failure_ = "unexpected Game files step";
        return none;
    }
    if (expected_ == view::Step::first_run) {
        if (!model.files.offers_other_game ||
            std::ranges::find(layout.focus_order, view::Control{choose_totala}) ==
                layout.focus_order.end()) {
            failure_ = "Game files does not offer both games";
            return none;
        }
        expected_ = first_package_.empty() ? view::Step::ready_to_copy : view::Step::looking;
        return choose_folder;
    }
    if (expected_ == view::Step::ready_to_copy) {
        const auto& rows = model.parts;
        if (rows.size() != view::kingdoms_part_count ||
            rows.front().kind != view::PartKind::kingdoms_base || rows.front().has_switch ||
            rows[1].kind != view::PartKind::kingdoms_iron_plague || !rows[1].has_switch ||
            !rows[1].on || !rows[3].has_switch) {
            failure_ = "Kingdoms parts or switches missing";
            return none;
        }
        const bool shown = std::ranges::any_of(layout.list.items, [](const auto& item) {
            return std::ranges::find(item.lines, "Iron Plague") != item.lines.end();
        });
        if (!shown) {
            failure_ = "Ready to copy did not draw Iron Plague";
            return none;
        }
        std::cout << "Kingdoms Ready to copy: " << rows.size() << " parts, Iron Plague, "
                  << model.copy_bytes << " bytes\n";
        expected_ = view::Step::ready_to_play;
        return copy;
    }
    if (model.ready_summary.find("Iron Plague") == std::string::npos) {
        failure_ = "the copy lacks Iron Plague";
        return none;
    }
    if (held != 0) {
        failure_ = "the picker still holds the source";
        return none;
    }
    played_ = true;
    return play;
}

int KingdomsCheck::finish(int status) const {
    std::cout << "game-files check: kingdoms: ";
    if (!failure_.empty())
        std::cout << "failed: " << failure_ << '\n';
    else if (!played_)
        std::cout << "failed: the screen did not reach Play\n";
    else if (status != 0)
        std::cout << "failed: the game ended with status " << status << '\n';
    else {
        std::cout << "passed\n";
        return 0;
    }
    return 1;
}

int finish_files_check(
    const StartOptions& options, int status, int (*other)(const StartOptions&, int)
) {
    return options.game == "kingdoms" ? kingdoms_check().finish(status) : other(options, status);
}

} // namespace oa::app
