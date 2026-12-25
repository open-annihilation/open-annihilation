// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The chat line's panel over the running match: TALK.GUI on the bottom bar,
// and TALK2.GUI, which its Options button opens over it, with who hears the
// line. The match goes on taking orders beside it.
#include "oa/app/runtime.hpp"
#include "oa_layer.hpp"
#include "panel_first_draw.hpp"
#include "oa/app/view_rules.hpp"
#include "oa/base/text.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/present/game_text.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/ui/frontend_renderer/game_text.hpp"
#include "oa/ui/frontend_renderer/indexed_picture.hpp"
#include "oa/ui/frontend_renderer/text_field.hpp"
#include "oa/ui/gui_layout/gui_gadget.hpp"
#include "oa/ui/hud/chat_panel.hpp"
#include "oa/ui/hud/team_panels.hpp"
#include "oa/ui/kit/input.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace oa::app {

namespace {

namespace hud = oa::ui::hud;
namespace layout = oa::ui::display_layout;

// The choices SENDTYPE steps through: everyone, allies, enemies and chosen players.
constexpr int kChatModes = 4;
constexpr const char* kTalkField = "TALK";
constexpr std::string_view kConsoleArt = "CONSOLE";
constexpr std::string_view kTargetsPanel = "TALK2.GUI";
constexpr std::string_view kLogoPrefix = "LOGO";
/// The columns between the chat line's box and its text in the modern fonts,
/// and the rows above and below the TALK field the line may take, or that a
/// line risen over the battlefield keeps clear above and below it, in source
/// pixels.
constexpr int kChatTextInset = 2;
/// The palette colour of the chat line's text in the modern fonts.
constexpr uint8_t kChatTextColor = 255;

/// The stages a press turns a button through: a light of one stage is off or on.
std::size_t stages_of(const oa::ui::gui_layout::ButtonFields& button) {
    return button.stages > 1 ? static_cast<std::size_t>(button.stages) : 2U;
}

} // namespace

PanelRecords& Runtime::chat_panel_records() {
    auto& panel = chat_panel_;
    panel.typed = typed_game_text(chat_buffer_);
    panel.records = {
        .screen = &panel.screen,
        .stages = &panel.stages,
        .frames = &panel.frames,
        .typed = &panel.typed
    };
    return panel.records;
}

bool Runtime::load_chat_panel(const char* file) {
    auto& panel = chat_panel_;
    panel = {};
    // The controls in use while Options loads the other panel reach that one.
    std::ignore = chat_panel_records();
    try {
        panel.screen = renderer::load_screen(
            assets_, {oa::data::defs::gui_path(file), "", "palettes/guipal.pal", "", kCommonGuiArt}
        );
    } catch (const std::exception& error) {
        std::cerr << file << " unavailable: " << error.what() << '\n';
        return false;
    }
    auto& screen = *panel.screen;
    auto& gadgets = screen.layout.gadgets;
    if (gadgets.empty()) {
        panel.screen.reset();
        return false;
    }
    // The root hangs above the screen's bottom edge, and its records in it.
    auto& root = gadgets.front().common;
    if (root.y < 0)
        root.y = static_cast<int16_t>(root.y + kCanvasHeight);
    panel.root = {root.x, root.y, root.width, root.height};
    for (std::size_t index = 1; index < gadgets.size(); ++index) {
        gadgets[index].common.x = static_cast<int16_t>(gadgets[index].common.x + root.x);
        gadgets[index].common.y = static_cast<int16_t>(gadgets[index].common.y + root.y);
    }
    panel.faced = file == kTargetsPanel;
    // CONSOLE is the picture of that name in the GAF file named as the panel.
    append_gaf_file(screen.sprites, panel.faced ? "anims/talk2.gaf" : "anims/talk.gaf");
    // TALK.GUI has no face: it covers the bar as far as CONSOLE does.
    if (!panel.faced)
        for (const auto& gadget : gadgets)
            if (const auto* art = renderer::gui_sequence(screen.sprites, gadget.common.name);
                art != nullptr && !art->frames.empty() &&
                oa::base::text::iequals(gadget.common.name, kConsoleArt)) {
                panel.root.x = gadget.common.x;
                panel.root.width = art->frames.front().width;
            }
    screen.background.width = static_cast<uint32_t>(kCanvasWidth);
    screen.background.height = static_cast<uint32_t>(kCanvasHeight);
    screen.background.palette = match_palette_;
    return true;
}

hud::ChatHost Runtime::chat_host() {
    hud::ChatHost host = chat_line_host();
    host.refresh_player_slots = [](void* user) {
        auto& self = *static_cast<Runtime*>(user);
        hud::update_player_rows(
            self.match_->state(), panel_record_controls(self.chat_panel_records()), true
        );
    };
    return host;
}

bool Runtime::open_chat_panel() {
    chat_panel_ = {};
    if (!match_)
        return false;
    const hud::PanelLoader loader = chat_panel_loader();
    return hud::open_chat_panel(
        match_->state(),
        panel_session_kind(),
        chat_draft_,
        loader,
        panel_record_controls(chat_panel_records()),
        chat_host()
    );
}

hud::PanelLoader Runtime::chat_panel_loader() {
    hud::PanelLoader loader{};
    loader.user = this;
    loader.load = [](void* user, const char* name, const oa::Unit*, int32_t) {
        return static_cast<Runtime*>(user)->load_chat_panel(name);
    };
    return loader;
}

void Runtime::close_chat_panel() {
    if (match_)
        std::ignore = hud::chat_panel_click(
            match_->state(), panel_session_kind(), nullptr, 0, chat_draft_, {}, {}, {}, {}
        );
    chat_panel_ = {};
}

void Runtime::click_chat_panel(std::size_t index) {
    if (!match_ || !chat_panel_.screen || index >= chat_panel_.screen->layout.gadgets.size())
        return;
    const auto& gadget = chat_panel_.screen->layout.gadgets[index];
    const auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields);
    if (button == nullptr)
        return;
    // SENDTO loads the other panel, which takes the record's name with it.
    const std::string name = gadget.common.name;
    const auto controls = panel_record_controls(chat_panel_records());
    const auto control = static_cast<int32_t>(index);
    const auto next = (static_cast<std::size_t>(controls.value(controls.user, control)) + 1U) %
                      stages_of(*button);
    controls.set_value(controls.user, control, static_cast<int32_t>(next));
    const hud::HudEvents events{
        this,
        [](void* user, const char* sound) { static_cast<Runtime*>(user)->play_ui_sound(sound, 0); },
        nullptr
    };
    std::ignore = hud::chat_panel_click(
        match_->state(),
        panel_session_kind(),
        name.c_str(),
        control,
        chat_draft_,
        chat_panel_loader(),
        controls,
        chat_host(),
        events
    );
}

std::optional<layout::Rect> Runtime::chat_panel_area() const {
    if (!chat_composing_ || !chat_panel_.screen || touch_controls_active() ||
        layout::placed_mode(match_layout_))
        return std::nullopt;
    const auto& root = chat_panel_.root;
    return layout::source_panel_to_canvas(match_layout_, root.x, root.y, root.width, root.height);
}

std::optional<layout::Point> Runtime::chat_panel_point(float x, float y) const {
    const auto area = chat_panel_area();
    const auto column = static_cast<int>(x);
    const auto row = static_cast<int>(y);
    if (!area || area->width <= 0 || area->height <= 0 || column < area->x || row < area->y ||
        column >= area->x + area->width || row >= area->y + area->height)
        return std::nullopt;
    const auto& root = chat_panel_.root;
    return layout::Point{
        root.x + (column - area->x) * root.width / area->width,
        root.y + (row - area->y) * root.height / area->height
    };
}

std::size_t Runtime::chat_panel_button_at(layout::Point point) const {
    const auto& gadgets = chat_panel_.screen->layout.gadgets;
    for (std::size_t index = 1; index < gadgets.size(); ++index) {
        const auto& record = gadgets[index].common;
        if (record.active != 0 &&
            std::holds_alternative<oa::ui::gui_layout::ButtonFields>(gadgets[index].fields) &&
            point.x >= record.x && point.x < record.x + record.width && point.y >= record.y &&
            point.y < record.y + record.height)
            return index;
    }
    return 0;
}

bool Runtime::chat_panel_pointer(const SDL_Event& event, float x, float y) {
    const bool pressed = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    if (!pressed && event.type != SDL_EVENT_MOUSE_BUTTON_UP)
        return false;
    const auto point = chat_panel_point(x, y);
    if (pressed) {
        chat_panel_press_ = {};
        if (!point || screen_ != Screen::match || match_paused_ || match_finished_)
            return false;
        // A press on the panel is the panel's alone: it starts no drag box
        // and gives no order.
        chat_panel_press_.button = event.button.button;
        if (event.button.button == SDL_BUTTON_LEFT)
            chat_panel_press_.gadget = chat_panel_button_at(*point);
        return true;
    }
    if (chat_panel_press_.button == 0 || chat_panel_press_.button != event.button.button)
        return false;
    const auto held = std::exchange(chat_panel_press_, {}).gadget;
    if (held != 0 && point && chat_panel_button_at(*point) == held)
        click_chat_panel(held);
    return true;
}

void Runtime::compose_chat_panel(bool typed_shown) {
    auto& panel = chat_panel_;
    auto& screen = *panel.screen;
    auto& background = screen.background;
    const auto& gadgets = screen.layout.gadgets;
    // The bottom bar shows round CONSOLE's own outline.
    background.rgb.assign(
        static_cast<std::size_t>(background.width) * background.height * 3U, uint8_t{0}
    );
    const auto columns = std::min(background.width, match_hud_cpu_.width);
    for (auto row = static_cast<uint32_t>(std::max(panel.root.y, layout::kSourceBottomBarY));
         row < std::min(background.height, match_hud_cpu_.height);
         ++row)
        std::copy_n(
            match_hud_cpu_.rgb.begin() +
                static_cast<std::ptrdiff_t>(std::size_t{row} * match_hud_cpu_.width * 3U),
            std::size_t{columns} * 3U,
            background.rgb.begin() +
                static_cast<std::ptrdiff_t>(std::size_t{row} * background.width * 3U)
        );
    if (panel.faced)
        if (const auto* tile = renderer::gui_sequence(screen.shared_sprites, kBackTile))
            draw_back_tile(background, gadgets.front().common, *tile, match_palette_);
    std::vector<renderer::ButtonPresentation> buttons;
    std::optional<renderer::SourceRect> field;
    std::vector<std::pair<std::size_t, renderer::SourceRect>> logos;
    for (std::size_t index = 1; index < gadgets.size(); ++index) {
        const auto& record = gadgets[index].common;
        if (oa::base::text::iequals(record.name, kConsoleArt)) {
            if (const auto* art = renderer::gui_sequence(screen.sprites, record.name))
                std::ignore = renderer::draw_skin(
                    background.rgb,
                    background.width,
                    background.height,
                    *art,
                    record.x,
                    record.y,
                    record.width,
                    record.height,
                    match_palette_
                );
            continue;
        }
        if (record.type == oa::ui::gui_layout::GadgetType::text_box) {
            field = renderer::SourceRect{record.x, record.y, record.width, record.height};
            // It is black, whatever the picture has there.
            blacken_field(background, record);
            continue;
        }
        const auto stage_in = [&record](const std::map<std::string, std::size_t>& shown) {
            const auto found = shown.find(record.name);
            return found != shown.end() ? found->second : std::size_t{0};
        };
        renderer::ButtonPresentation shown;
        shown.name = record.name;
        if (record.type == oa::ui::gui_layout::GadgetType::hot_surface) {
            if (record.active == 0 ||
                !oa::base::text::iequals(record.name.substr(0, kLogoPrefix.size()), kLogoPrefix))
                continue;
            logos.emplace_back(
                stage_in(panel.frames),
                renderer::SourceRect{record.x, record.y, record.width, record.height}
            );
            continue;
        } else if (record.type == oa::ui::gui_layout::GadgetType::button) {
            if (index == chat_panel_press_.gadget)
                shown.condition = renderer::ButtonCondition::pressed;
            shown.gaf_frame = stage_in(panel.stages);
            shown.text_stage = shown.gaf_frame;
        } else
            continue;
        buttons.push_back(std::move(shown));
    }
    std::vector<renderer::DrawFault> faults;
    renderer::render_screen_into(panel.frame, screen, buttons, {}, &faults);
    for (const auto& fault : faults)
        report_data_fault("chat panel: " + renderer::describe_draw_fault(fault));
    // A player's logo is its colour's frame of the game's logos, stretched.
    if (const auto* art = renderer::gui_sequence(screen.global_sprites, "32xlogos"))
        for (const auto& [colour, place] : logos) {
            if (colour >= art->frames.size())
                continue;
            const auto& logo = art->frames[colour];
            if (logo.compressed || !logo.layers.empty())
                continue;
            renderer::draw_picture(
                panel.frame,
                match_palette_,
                {logo.width, logo.height, logo.pixels},
                place,
                {0,
                 0,
                 static_cast<int32_t>(panel.frame.width),
                 static_cast<int32_t>(panel.frame.height)}
            );
        }
    stamp_colour_cell_markers(panel.frame, screen.layout, match_palette_, false);
    if (!field || !typed_shown)
        return;
    draw_typed_field(panel.frame, screen, *field);
}

void say_in_battle(Runtime& runtime, std::string_view words, bool to_allies) {
    const auto press = [&runtime](std::string_view name) {
        const auto& screen = runtime.chat_panel_.screen;
        for (std::size_t index = 1; screen && index < screen->layout.gadgets.size(); ++index) {
            const auto& common = screen->layout.gadgets[index].common;
            if (common.active != 0 && oa::base::text::iequals(common.name, name)) {
                runtime.click_chat_panel(index);
                return;
            }
        }
        throw std::runtime_error("the chat line has no " + std::string(name));
    };
    const auto& game = runtime.match_->state().game;
    const auto mode = to_allies ? OA_CHAT_MODE_ALLIES : OA_CHAT_MODE_EVERYONE;
    runtime.open_chat_line();
    if (game.chat_mode != mode)
        press("SENDTO");
    for (int presses = 0; game.chat_mode != mode && presses < kChatModes; ++presses)
        press("SENDTYPE");
    if (game.chat_mode != mode)
        throw std::runtime_error("the chat line's Options do not choose who hears it");
    runtime.chat_buffer_ = words;
    runtime.submit_chat_line();
}

std::string_view Runtime::chat_before_caret() const {
    const std::string_view line = chat_buffer_;
    return line.substr(0, line.size() - std::min(chat_after_caret_, line.size()));
}

std::string_view Runtime::chat_after_caret() const {
    return std::string_view(chat_buffer_).substr(chat_before_caret().size());
}

void Runtime::type_chat_text(std::string_view text) {
    chat_buffer_.insert(chat_before_caret().size(), text);
}

std::optional<oa::ui::kit::Key> Runtime::chat_edit_key(SDL_Keycode key) {
    using oa::ui::kit::Key;
    switch (key) {
    case SDLK_BACKSPACE:
        return Key::backspace;
    case SDLK_DELETE:
        return Key::delete_forward;
    case SDLK_LEFT:
        return Key::left;
    case SDLK_RIGHT:
        return Key::right;
    case SDLK_HOME:
        return Key::home;
    case SDLK_END:
        return Key::end;
    default:
        return std::nullopt;
    }
}

void Runtime::edit_chat_line(oa::ui::kit::Key key) {
    oa::ui::kit::TextField line{chat_buffer_, chat_before_caret().size()};
    std::ignore = oa::ui::kit::edit_text(line, key);
    chat_after_caret_ = line.text.size() - line.caret;
    chat_buffer_ = std::move(line.text);
}

void Runtime::draw_typed_field(
    renderer::Surface& surface,
    const renderer::ScreenResources& screen,
    const renderer::SourceRect& rect
) {
    // A line longer than the field shows the text up to its caret, where the
    // player types.
    std::string_view line = chat_before_caret();
    std::string typed = typed_game_text(line);
    const std::string composition = typed_game_text(chat_composition_);
    const auto width = [&screen](std::string_view text) {
        return renderer::measure_fnt_game_text(screen.font, text, false);
    };
    const int32_t room = rect.width - 1 - width(composition);
    while (!line.empty() && width(typed) > room) {
        line.remove_prefix(
            std::clamp<std::size_t>(oa::present::utf8_sequence(line).bytes, 1, line.size())
        );
        typed = typed_game_text(line);
    }
    const std::string after = typed_game_text(chat_after_caret());
    const auto* cursor = &match_palette_[renderer::text_cursor_entry * 4U];
    // The chat line and the silent player's window light what is typed less
    // than a dialog's field does, as 3.1c does.
    renderer::draw_text_field(
        surface,
        screen,
        {.rect = rect,
         .text = typed,
         .composition = composition,
         .after = after,
         .focused = true,
         .light = renderer::battle_field_light,
         .cursor = {cursor[0], cursor[1], cursor[2]}}
    );
}

void Runtime::darken_panel_under_chat_line() {
    // A menu or a team panel has darkened it already. With the touch controls
    // on the line lies over the battlefield, and no panel opens.
    if (!chat_panel_.screen || touch_controls_active() || match_paused_ || !match_hud_ ||
        match_hud_->layout.gadgets.empty())
        return;
    const auto& root = match_hud_->layout.gadgets.front().common;
    renderer::shade_panel_below(
        match_hud_cpu_,
        root.x,
        root.y,
        root.width,
        root.height,
        match_palette_,
        display_.context.shade_table
    );
}

void Runtime::draw_chat_entry() {
    // With the touch controls on, the line stands over the battlefield in
    // the overlays' area instead (draw_risen_chat_line), on a phone, whose
    // HUD shows no bottom bar, and on a tablet alike.
    if (!chat_composing_ || !chat_panel_.screen || touch_controls_active())
        return;
    // In the modern fonts the line is drawn at the text size, centred on the
    // field while the field and the rows above and below it hold it; a
    // taller line rises over the battlefield (draw_risen_chat_line). The
    // input method's composition is underlined.
    const auto box = chat_text_box();
    std::optional<ChatLineLayers> layers;
    if (box)
        layers = chat_line_layers(1, box->width - 2 * kChatTextInset);
    compose_chat_panel(!layers.has_value());
    const auto& root = chat_panel_.root;
    const int top = std::max(root.y, layout::kSourceBottomBarY);
    const int rows = root.y + root.height - top;
    scale_blit(
        paint_target(),
        chat_panel_.frame,
        root.x,
        top,
        root.width,
        rows,
        root.x,
        top,
        root.width,
        rows
    );
    if (!layers || layers->text.height > box->height + 2 * kChatTextInset)
        return;
    const int pen = box->x + kChatTextInset;
    const int baseline = box->y + (box->height - layers->text.height) / 2 + layers->text.baseline;
    std::ignore = paint_modern_text(layers->text, pen, baseline, palette_rgb(kChatTextColor));
    draw_chat_cursor(*layers, pen, baseline, 1);
    if (const auto& composition = layers->composition)
        fill_hud_rect(
            pen + composition->left,
            baseline + composition->row,
            composition->width,
            composition->thickness,
            kChatTextColor
        );
}

void Runtime::draw_chat_cursor(const ChatLineLayers& line, int pen, int baseline, int scale) {
    fill_hud_rect(
        pen + line.cursor,
        baseline - line.text.baseline,
        scale,
        line.text.height,
        static_cast<uint8_t>(renderer::text_cursor_entry)
    );
}

void Runtime::draw_chat_panel_over_battlefield() {
    const auto area = chat_panel_area();
    if (!area || chat_panel_.frame.rgb.empty())
        return;
    const auto& root = chat_panel_.root;
    const auto at = canvas_paint(area->x, area->y);
    scale_blit(
        paint_target(),
        chat_panel_.frame,
        at.x,
        at.y,
        area->width,
        area->height,
        root.x,
        root.y,
        root.width,
        root.height
    );
}

std::optional<Runtime::ChatLineLayers> Runtime::chat_line_layers(int scale, int width) {
    const oa::formats::fnt::Font* font = match_label_font();
    if (font == nullptr)
        return std::nullopt;
    const std::string typed = typed_game_text(chat_before_caret());
    const std::string before = typed + typed_game_text(chat_composition_);
    const std::string line = before + typed_game_text(chat_after_caret());
    const auto runs = renderer::split_game_text(line, renderer::fnt_font_characters(*font), true);
    if (runs.size() != 1 || !runs.front().modern)
        return std::nullopt;
    // A line wider than its box shows the text up to its caret, with room for
    // the cursor, and what still fits after it; its box is its background.
    const auto& run = runs.front();
    const auto face = renderer::fnt_font_face(*font);
    const int32_t room = width - 2 * oa::present::text_border(scale, run.size) - scale;
    const bool utf8 = game_text_utf8();
    const std::string_view text = run.text;
    const std::size_t caret =
        std::min(oa::present::decode_game_text(before, utf8).size(), text.size());
    const std::size_t from =
        oa::present::modern_text_tail(text.substr(0, caret), face, scale, run.size, room);
    std::string_view shown = text.substr(from);
    if (caret < text.size())
        shown = shown.substr(
            0,
            std::max(caret - from, oa::present::modern_text_fit(shown, face, scale, run.size, room))
        );
    auto drawn = oa::present::modern_text(shown, face, scale, run.size, false);
    if (!drawn)
        return std::nullopt;
    ChatLineLayers layers;
    layers.cursor =
        caret == text.size()
            ? drawn->advance
            : oa::present::modern_text_advance(shown.substr(0, caret - from), face, scale, run.size)
                  .value_or(0);
    layers.text = std::move(*drawn);
    // The composition follows the typed text before the caret, as much of it
    // as the line shows.
    if (!chat_composition_.empty() && caret > from) {
        const std::size_t begins = oa::present::decode_game_text(typed, utf8).size();
        layers.composition = oa::present::modern_text_underline(
            shown, face, scale, run.size, std::max(begins, from) - from, caret - from
        );
    }
    return layers;
}

void Runtime::underline_typed_composition(
    const oa::formats::fnt::Font& font,
    int x,
    int y,
    std::string_view before,
    std::string_view composition,
    int scale
) {
    if (composition.empty())
        return;
    // On the line's last row, under the composition's characters.
    const int left = x + match_text_width(font, typed_game_text(before), scale);
    const int width = match_text_width(font, typed_game_text(composition), scale);
    const int row = y + (static_cast<int>(oa::formats::fnt::line_height(font)) - 1 -
                         oa::formats::fnt::row_lift(font)) *
                            scale;
    fill_hud_rect(left, row, width, scale, kChatTextColor);
}

void Runtime::draw_risen_chat_line() {
    // The silent player's window has the line in a field of its own.
    if (silent_player_shown() && !touch_controls_active())
        return;
    if (!chat_composing_)
        return;
    // With the touch controls on, every line stands over the battlefield
    // (draw_chat_entry leaves the TALK field alone then); without them only
    // a line taller than the TALK field and the rows round it rises.
    const bool touch = touch_controls_active();
    std::optional<HudRect> box;
    if (!touch) {
        box = chat_text_box();
        if (!box)
            return;
        const auto in_box = chat_line_layers(1, box->width - 2 * kChatTextInset);
        if (!in_box || in_box->text.height <= box->height + 2 * kChatTextInset)
            return;
    }
    // Across the overlays' area (the battlefield, or with the touch controls
    // on the part of it they leave clear), standing on its bottom edge, the
    // text from the column the field's text starts at, or from the area's
    // left with the touch controls on; in canvas pixels.
    namespace layout = oa::ui::display_layout;
    const int scale = hud_text_scale();
    const auto area = overlay_area();
    const int left = area.x;
    const int right = area.x + area.width;
    const int inset = kChatTextInset * scale;
    int pen = left + inset;
    if (box) {
        const auto field = layout::source_to_canvas(
            match_layout_, box->x + kChatTextInset, layout::kSourceBottomBarY
        );
        pen = std::clamp(field.x, left + inset, right);
    }
    const auto layers = chat_line_layers(scale, right - pen - inset);
    if (right <= left)
        return;
    // The targets TALK2.GUI shows lie over the battlefield too: the line
    // stands on them.
    int bottom = area.y + area.height;
    if (const auto panel = chat_panel_area(); panel && chat_panel_.faced)
        bottom = std::clamp(panel->y, area.y, bottom);
    // Standing on the area's bottom edge, or where the player put the line
    // (Arrange overlays).
    const auto placed_at = [&](int top) {
        const layout::Rect shown = oa_layer().overlay_shown(
            overlay_placement::chat_line, {left, top, right - left, bottom - top}
        );
        return canvas_paint(shown.x, shown.y);
    };
    if (layers) {
        const int top = std::max(bottom - layers->text.height - 2 * inset, area.y);
        const auto at = placed_at(top);
        fill_hud_rect(at.x, at.y, right - left, bottom - top, view_rules::chat_backdrop_color);
        const int baseline = at.y + inset + layers->text.baseline;
        std::ignore = paint_modern_text(
            layers->text, at.x + pen - left, baseline, palette_rgb(kChatTextColor)
        );
        draw_chat_cursor(*layers, at.x + pen - left, baseline, scale);
        // The input method's composition is underlined.
        if (const auto& composition = layers->composition)
            fill_hud_rect(
                at.x + pen - left + composition->left,
                baseline + composition->row,
                composition->width,
                composition->thickness,
                kChatTextColor
            );
        return;
    }
    // The game's fonts draw the line: with the touch controls on it stands
    // in the overlays' area all the same, as much of it before the caret as
    // fits, the cursor, and what still fits after it, on the same box.
    const oa::formats::fnt::Font* font = touch ? match_label_font() : nullptr;
    if (font == nullptr)
        return;
    const std::string typed = std::string(chat_before_caret()) + chat_composition_;
    const int room = right - pen - inset;
    std::size_t from = 0;
    std::string line = typed_game_text(typed);
    while (from < typed.size() && match_text_width(*font, line, scale) > room - scale) {
        const auto character = oa::present::utf8_sequence(std::string_view(typed).substr(from));
        from += std::max<std::size_t>(character.bytes, 1);
        line = typed_game_text(std::string_view(typed).substr(from));
    }
    const int cursor = match_text_width(*font, line, scale);
    std::string after(chat_after_caret());
    while (!after.empty() &&
           match_text_width(*font, typed_game_text(after), scale) > room - scale - cursor)
        after.erase(oa::present::last_character_start(after));
    const int text_height = static_cast<int>(oa::formats::fnt::line_height(*font)) * scale;
    const int top = std::max(bottom - text_height - 2 * inset, area.y);
    const auto at = placed_at(top);
    fill_hud_rect(at.x, at.y, right - left, bottom - top, view_rules::chat_backdrop_color);
    draw_match_text(font, at.x + pen - left, at.y + inset, line, kChatTextColor, scale);
    if (!after.empty())
        draw_match_text(
            font,
            at.x + pen - left + cursor,
            at.y + inset,
            typed_game_text(after),
            kChatTextColor,
            scale
        );
    fill_hud_rect(
        at.x + pen - left + cursor,
        at.y + inset,
        scale,
        text_height,
        static_cast<uint8_t>(renderer::text_cursor_entry)
    );
    // The input method's composition, as much of it as the line shows, is
    // underlined.
    const std::size_t composed = std::max(chat_before_caret().size(), from);
    if (!chat_composition_.empty() && composed < typed.size())
        underline_typed_composition(
            *font,
            at.x + pen - left,
            at.y + inset,
            std::string_view(typed).substr(from, composed - from),
            std::string_view(typed).substr(composed),
            scale
        );
}

std::optional<Runtime::HudRect> Runtime::chat_text_box() const {
    if (!chat_panel_.screen)
        return std::nullopt;
    for (const auto& gadget : chat_panel_.screen->layout.gadgets)
        if (gadget.common.type == oa::ui::gui_layout::GadgetType::text_box &&
            oa::base::text::iequals(gadget.common.name, kTalkField))
            return HudRect{
                gadget.common.x, gadget.common.y, gadget.common.width, gadget.common.height
            };
    return std::nullopt;
}

} // namespace oa::app
