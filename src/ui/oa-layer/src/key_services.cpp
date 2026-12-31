// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The key services both games answer the OA layer with (key_services.hpp).

#include "oa/ui/oa_layer/key_services.hpp"

#include "oa/data/input_actions/actions.hpp"
#include "oa/data/key_library/library.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/mini_window.hpp"
#include "oa/ui/oa_layer/key_editor_screen.hpp"
#include "oa/ui/oa_layer/window_placement.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <limits>
#include <utility>

namespace oa::ui::oa_layer {

namespace {

namespace editor = oa::ui::key_editor;
namespace keys = oa::ui::key_bindings;
namespace kit = oa::ui::kit;
namespace layout = oa::ui::display_layout;
namespace library = oa::data::key_library;

/// An interface sentence with one token replaced. The lookup is copied first.
///
/// @param english the catalogue sentence
/// @param token the placeholder, including braces
/// @param value the replacement
/// @return the sentence
std::string
chip_sentence(std::string_view english, std::string_view token, std::string_view value) {
    std::string text{oa::data::languages::interface_text(english)};
    const auto at = text.find(token);
    if (at != std::string::npos)
        text.replace(at, token.size(), value);
    return text;
}

/// The English name of a modifier bit, or null.
///
/// @param bit one modifier bit
/// @return SHIFT, CTRL, ALT or META
const char* modifier_label(uint8_t bit) {
    if (bit == keys::shift)
        return "SHIFT";
    if (bit == keys::ctrl)
        return "CTRL";
    if (bit == keys::alt)
        return "ALT";
    if (bit == keys::meta)
        return "META";
    return nullptr;
}

} // namespace

uint8_t key_modifiers(uint16_t modifiers) noexcept {
    uint8_t bits = 0;
    if ((modifiers & SDL_KMOD_CTRL) != 0)
        bits = static_cast<uint8_t>(bits | keys::ctrl);
    if ((modifiers & SDL_KMOD_SHIFT) != 0)
        bits = static_cast<uint8_t>(bits | keys::shift);
    if ((modifiers & SDL_KMOD_ALT) != 0)
        bits = static_cast<uint8_t>(bits | keys::alt);
    if ((modifiers & SDL_KMOD_GUI) != 0)
        bits = static_cast<uint8_t>(bits | keys::meta);
    return bits;
}

std::string screen_action_for_key(
    const keys::KeyResolver& resolver,
    std::span<const keys::ActionEvent> events,
    uint32_t sdl_key,
    uint16_t modifiers
) {
    constexpr std::string_view screen_actions = "ui.screen-";
    for (const keys::ActionEvent& fed : events)
        if (fed.action.starts_with(screen_actions) &&
            (fed.phase == keys::Phase::pressed || fed.phase == keys::Phase::repeated))
            return std::string(fed.action);
    if (!resolver.ready())
        return {};
    keys::InputEvent input;
    input.kind = keys::InputKind::key;
    input.down = true;
    input.key_code = sdl_key;
    input.modifiers = key_modifiers(modifiers);
    std::string best;
    int best_rank = -1;
    for (const keys::Bound& bound : resolver.dispatcher().bindings().actions) {
        if (!bound.id.starts_with(screen_actions))
            continue;
        for (const keys::BoundChord& binding : bound.chords) {
            if (keys::match_bound(
                    binding, input, resolver.dispatcher().keyboard(), resolver.platform()
                ) == keys::Match::none)
                continue;
            const int ranked = keys::rank(binding.chord);
            if (ranked > best_rank) {
                best_rank = ranked;
                best = bound.id;
            }
        }
    }
    return best;
}

bool key_means_action(
    const keys::KeyResolver& resolver,
    std::span<const keys::ActionEvent> events,
    std::string_view id,
    uint32_t sdl_key,
    uint16_t modifiers
) {
    for (const keys::ActionEvent& fed : events)
        if (fed.action == id &&
            (fed.phase == keys::Phase::pressed || fed.phase == keys::Phase::repeated))
            return true;
    if (!resolver.ready())
        return false;
    keys::InputEvent input;
    input.kind = keys::InputKind::key;
    input.down = true;
    input.key_code = sdl_key;
    const auto place =
        static_cast<uint32_t>(SDL_GetScancodeFromKey(static_cast<SDL_Keycode>(sdl_key), nullptr));
    input.scancode = place < keys::scancode_limit ? static_cast<uint16_t>(place) : uint16_t{0};
    input.modifiers = key_modifiers(modifiers);
    for (const keys::Bound& bound : resolver.dispatcher().bindings().actions) {
        if (bound.id != id)
            continue;
        for (const keys::BoundChord& binding : bound.chords)
            if (keys::match(
                    binding.chord, input, resolver.dispatcher().keyboard(), resolver.platform()
                ) == keys::Match::exact)
                return true;
    }
    return false;
}

std::string clipboard_line() {
    char* clipboard = SDL_GetClipboardText();
    std::string line = clipboard != nullptr ? clipboard : "";
    SDL_free(clipboard);
    line.resize(std::min(line.size(), line.find_first_of("\r\n")));
    return line;
}

std::string latched_words(std::string_view id) {
    const oa::data::input_actions::Action* action = oa::data::input_actions::find(id);
    const std::string_view name = action != nullptr ? action->words.name : id;
    return chip_sentence("{name} · latched", "{name}", kit::mini_capitals(name));
}

std::vector<KeyLatch> key_latches(const keys::KeyResolver& resolver) {
    std::vector<KeyLatch> on;
    if (!resolver.ready())
        return on;
    for (const std::string& id : resolver.dispatcher().latches().shown())
        on.push_back({"d:" + id, {latched_words(id), true}});
    const uint8_t locked = resolver.dispatcher().sticky().locked();
    for (const uint8_t bit : resolver.dispatcher().sticky().shown()) {
        const char* label = modifier_label(bit);
        if (label == nullptr)
            continue;
        const bool stays = (locked & bit) != 0;
        const char* sentence = stays ? "{modifier} · locked" : "{modifier} · next key or click";
        on.push_back(
            {"s:" + std::to_string(bit), {chip_sentence(sentence, "{modifier}", label), stays}}
        );
    }
    return on;
}

void fill_mod_layouts(
    engine_settings::Dialog& dialog,
    engine_settings::EngineSettings& current,
    const std::filesystem::path& keys_folder,
    const oa::platform::preferences::Values& values
) {
    dialog.key_layouts.clear();
    for (const auto& installed : library::list_installed(keys_folder).layouts) {
        const auto& layout = installed.manifest;
        if (installed.origin == library::Origin::own || layout.id.starts_with("own-"))
            continue;
        engine_settings::KeyLayoutChoice choice;
        choice.id = layout.id;
        choice.name = layout.name.empty() ? layout.id : layout.name;
        choice.made_for = !dialog.played_mod_id.empty() &&
                          std::ranges::any_of(layout.works_with, [&](const auto& condition) {
                              return condition.id == dialog.played_mod_id;
                          });
        dialog.key_layouts.push_back(std::move(choice));
    }
    std::string chosen{"same"};
    if (!dialog.played_mod_id.empty()) {
        const auto key =
            std::string(engine_settings::key::keys_layout) + "." + dialog.played_mod_id;
        if (const auto found = values.find(key); found != values.end() && !found->second.empty())
            chosen = found->second;
    }
    dialog.key_layout_for_mod = chosen;
    dialog.opened.key_layout_for_mod = chosen;
    dialog.chosen.key_layout_for_mod = chosen;
    current.key_layout_for_mod = chosen;
}

bool change_mod_layout(
    const engine_settings::Dialog& dialog, oa::platform::preferences::Values& values
) {
    if (dialog.played_mod_id.empty())
        return false;
    const auto key = std::string(engine_settings::key::keys_layout) + "." + dialog.played_mod_id;
    const auto& id = dialog.chosen.key_layout_for_mod;
    const std::string chosen = id.empty() ? "same" : id;
    const auto found = values.find(key);
    if (found == values.end() || found->second.empty()) {
        if (chosen == "same")
            return false;
    } else if (found->second == chosen)
        return false;
    values[key] = chosen;
    return true;
}

KeyLayoutShown
key_layout_shown(const keys::KeyResolver& resolver, const std::filesystem::path& keys_folder) {
    KeyLayoutShown shown;
    if (const keys::Layout* own = resolver.own()) {
        constexpr auto most = static_cast<std::size_t>(std::numeric_limits<int32_t>::max());
        shown.changes = static_cast<int32_t>(std::min(own->bindings.size(), most));
    }
    const keys::Layout* chosen = resolver.chosen();
    if (chosen == nullptr || chosen->id.empty())
        return shown;
    const library::Listing listing = library::list_installed(keys_folder);
    const library::Installed* installed = library::find(listing, chosen->id);
    shown.name = installed != nullptr && !installed->manifest.name.empty()
                     ? installed->manifest.name
                     : chosen->id;
    return shown;
}

void fill_keys_overlay(
    const keys::KeyResolver& resolver,
    const KeyLayoutShown& layout,
    const keys::Contexts& contexts,
    const kit::Fonts* fonts,
    editor::OverlayInputs& inputs
) {
    inputs.text.shown = [](void*, std::string_view english) {
        return std::string(oa::data::languages::interface_text(english));
    };
    if (!resolver.ready())
        return;
    inputs.resolved = resolver.dispatcher().bindings();
    inputs.contexts = contexts;
    inputs.keyboard = resolver.dispatcher().keyboard();
    inputs.platform = screen_platform(resolver.platform(), fonts);
    inputs.layout_name = layout.name;
    inputs.changes = layout.changes;
}

KeysOverlayRoom keys_overlay_room(const LayerView& view, const layout::Rect& field) {
    const MatchDialogPlace place = OaLayer::match_dialog(
        *view.match_layout, view.interface_percent, view.fit_safe_area, view.window_size
    );
    KeysOverlayRoom made;
    made.scale_percent = place.scale_percent;
    const int32_t scale = std::max(place.scale_percent, int32_t{100});
    const int32_t left = window_placement::points_down(field.x, scale);
    const int32_t top = window_placement::points_down(field.y, scale);
    const int32_t right = window_placement::points_down(field.x + field.width, scale);
    const int32_t bottom = window_placement::points_down(field.y + field.height, scale);
    made.room.battlefield = {
        left, top, std::max(right - left, int32_t{0}), std::max(bottom - top, int32_t{0})
    };
    // The battlefield starts where the side column ends.
    made.room.column_right = left;
    made.room.size_class = place.size_class;
    return made;
}

layout::Rect keys_overlay_pixels(const kit::Rect& panel, int32_t scale_percent) {
    const kit::Rect pixels =
        scale_percent > 0 ? kit::to_canvas(panel, std::max(scale_percent, int32_t{100})) : panel;
    return {pixels.x, pixels.y, pixels.width, pixels.height};
}

layout::Rect keys_overlay_place(
    const OaLayer& layer, const layout::Rect& field, const editor::OverlayInputs& inputs
) {
    const LayerView view = layer.view();
    const kit::Fonts* fonts = layer.screen_fonts();
    if (!view.match || view.match_layout == nullptr || fonts == nullptr)
        return {};
    const KeysOverlayRoom room = keys_overlay_room(view, field);
    const editor::OverlayLayout laid =
        editor::overlay_layout(inputs, editor::overlay_groups(inputs), room.room, *fonts, 0);
    return keys_overlay_pixels(laid.panel, room.scale_percent);
}

} // namespace oa::ui::oa_layer
