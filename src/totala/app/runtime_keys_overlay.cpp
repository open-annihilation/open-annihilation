// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's side of the keys overlay. The overlay is a screen of
// the OA layer (src/ui/oa-layer/src/keys_overlay_screen.cpp), and reaches the
// match through the KeysOverlayHost filled here.

#include "oa/app/runtime.hpp"

#include "oa_layer.hpp"
#include "photo_state.hpp"

#include "oa/ui/oa_layer/key_services.hpp"
#include "oa/ui/oa_layer/keys_overlay_screen.hpp"

namespace oa::app {

namespace layer = oa::ui::oa_layer;

oa::ui::display_layout::Rect Runtime::keys_overlay_unplaced() {
    oa::ui::key_editor::OverlayInputs inputs;
    fill_keys_overlay(inputs);
    return layer::keys_overlay_place(oa_layer(), overlay_area(), inputs);
}

void Runtime::toggle_keys_overlay_screen() {
    layer::KeysOverlayHost host;
    host.context = this;
    host.layer = &oa_layer();
    host.playing = [](void* context) {
        const Runtime& runtime = *static_cast<const Runtime*>(context);
        return runtime.screen_ == Screen::match && runtime.match_ != nullptr &&
               !runtime.match_finished_;
    };
    host.stamp = [](void* context) { return static_cast<Runtime*>(context)->keys_overlay_stamp(); };
    host.edit_keys = [](void* context) {
        Runtime& runtime = *static_cast<Runtime*>(context);
        // Leave photo mode before the editor, as Settings does. The overlay
        // stays up until this press closes it: restoring the overlay from
        // entering would close the screen under the press.
        const bool in_photo = runtime.photo_mode();
        const bool overlay_on_enter =
            in_photo && runtime.photo_ != nullptr && runtime.photo_->keys_overlay;
        if (in_photo)
            runtime.leave_photo_mode(false, false);
        // Where the editor did not open, a panel that was closed on entering
        // closes, which is the overlay photo mode puts back.
        return runtime.open_key_editor({}) || (in_photo && !overlay_on_enter);
    };
    layer::toggle_keys_overlay(host);
}

} // namespace oa::app
