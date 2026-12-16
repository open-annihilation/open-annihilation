// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "settings_dialog.hpp"

#include "oa/ui/kit/components.hpp"
#include "oa/ui/settings/settings.hpp"

namespace oa::ui::settings {

void SettingsDialog::open(
    kit::Point viewport,
    oa::platform::text_font::FontStack* fonts,
    const SwitchHooks& hooks,
    const engine_settings::GameState& game
) {
    options_pending_ = false;
    hooks_ = &hooks;
    if (hooks.settings)
        current_ = *hooks.settings;
    fonts_.modern = fonts;
    fonts_.size_class = kit::size_class_of(viewport.x, viewport.y);
    const auto& size = kit::metrics_of(fonts_.size_class);
    origin_ = {(viewport.x - size.dialog_width) / 2, (viewport.y - size.dialog_height) / 2};
    engine_settings::open_dialog(
        dialog_,
        current_,
        engine_settings::default_settings({}),
        engine_settings::settings_locks(game),
        "v" OA_ENGINE_VERSION,
        dialog_.page
    );
    dialog_.game_controls = hooks.game_controls;
    dialog_.drawn_fonts = &fonts_;
    engine_settings::set_dialog_size_class(dialog_, fonts_.size_class);
}

kit::DisplayList SettingsDialog::layout() const {
    return engine_settings::geometry::dialog_list(dialog_, &fonts_);
}

void SettingsDialog::draw(const kit::Canvas& canvas, const kit::DisplayList& list) const {
    kit::paint(kit::placed_at(canvas, origin()), list);
}

bool SettingsDialog::finish(engine_settings::DialogAction action) {
    if (action == engine_settings::DialogAction::accepted) {
        if (hooks_->accept_settings)
            hooks_->accept_settings(hooks_->context, dialog_.chosen, dialog_.restored);
        current_ = dialog_.chosen;
        options_pending_ = dialog_.game_controls;
        return true;
    }
    return action == engine_settings::DialogAction::cancelled;
}

bool SettingsDialog::key(kit::Key key) {
    return finish(engine_settings::dialog_key(dialog_, key));
}

bool SettingsDialog::wheel(int x, int y, float notches) {
    return finish(engine_settings::dialog_wheel(dialog_, x - origin_.x, y - origin_.y, notches));
}

bool SettingsDialog::pointer(library::PointerKind kind, int x, int y) {
    x -= origin_.x;
    y -= origin_.y;
    if (kind == library::PointerKind::down)
        return finish(engine_settings::dialog_pointer_down(dialog_, x, y));
    if (kind == library::PointerKind::up)
        return finish(engine_settings::dialog_pointer_up(dialog_, x, y));
    return finish(engine_settings::dialog_pointer_move(dialog_, x, y));
}

} // namespace oa::ui::settings
