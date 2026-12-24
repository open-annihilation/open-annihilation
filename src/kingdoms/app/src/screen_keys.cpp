// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "screen_keys.hpp"

#include "runtime_calls.hpp"
#include "runtime_camera.hpp"

#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"

#include <memory>
#include <utility>

namespace oa::kingdoms::app {

namespace keys = oa::ui::key_bindings;

void ScreenKeys::reload() {
    using namespace runtime_calls;
    auto choices = read_camera_choices(
        runtime_.preferences_file, keys_folder(runtime_), played_mod(runtime_), runtime_.run_keys
    );
    const auto table = std::make_unique<ui::console::UnitKeys>();
    if (runtime_.store)
        ui::console::tdf_load_keys(*table, *runtime_.store);
    const bool left = runtime_.options.flag("InterfaceOptions", "UseLeftClickIface", true);
    // What fired names actions of the bindings that go.
    events_.clear();
    keys_.use(
        std::move(choices.keys),
        choices.platform,
        *table,
        left ? keys::PointerScheme::left_click : keys::PointerScheme::right_click,
        choices.keyboard
    );
}

BattleKeys& ScreenKeys::current() {
    if (!keys_.ready())
        reload();
    return keys_;
}

void ScreenKeys::take(const MenuEvent& event, const keys::Contexts& contexts) {
    events_.clear();
    const bool down = event.kind == MenuEvent::Kind::key;
    if (!down && event.kind != MenuEvent::Kind::key_up)
        return;
    auto input = match_calls::chord_event(runtime_.keyboard, event);
    input.kind = keys::InputKind::key;
    input.down = down;
    input.repeat = event.repeat;
    events_ = current().resolver().feed(input, contexts).events;
}

} // namespace oa::kingdoms::app
