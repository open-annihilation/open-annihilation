// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Composing the menu frame: the installation's layers, the background and
// its controls, the diplomacy and playback captions, the pointer's cursor
// drawn last, and the step and present the shell calls each frame.

#include "runtime_calls.hpp"
#include "runtime_camera.hpp"

namespace oa::kingdoms::app {

namespace {

/// The longest wait for the window's events between two frames, in
/// milliseconds: about sixty frames a second.
constexpr uint32_t kFrameWaitMs = 16;

/// Draws one layer's picture into the frame with its first pixel at (x, y).
bool draw_layer(
    Runtime& runtime,
    const oa::formats::tsf::Layer& layer,
    std::string_view list,
    int32_t x,
    int32_t y
) {
    const std::string file =
        std::string(list.substr(0, list.find_last_of("/\\") + 1)) + layer.filename;
    if (layer.anchor_x != 0 || layer.anchor_y != 0) {
        fail(runtime, "The picture " + file + " is placed by an anchor, which is not implemented.");
        return false;
    }
    if (auto problem = draw_jpeg(*runtime.store, file, *runtime.frame, x, y); !problem.empty()) {
        fail(runtime, std::move(problem));
        return false;
    }
    runtime.background = file;
    return true;
}

} // namespace

namespace runtime_calls {

bool draw_background(Runtime& runtime, const oa::formats::gui::Widget& root) {
    if (root.state < 0 || static_cast<std::size_t>(root.state) >= root.frames.size()) {
        fail(runtime, "The main menu names no background picture.");
        return false;
    }
    const oa::formats::gui::Frame& named = root.frames[static_cast<std::size_t>(root.state)];
    const std::string list = std::string(kPictureFolder) + named.gaf.text;
    const auto text = runtime.store->read_if_present(list);
    if (!text) {
        fail(runtime, "The picture list " + list + " is not in this installation.");
        return false;
    }
    const auto parsed = oa::formats::tsf::parse(
        std::string_view(reinterpret_cast<const char*>(text->bytes.data()), text->bytes.size())
    );
    if (!parsed.ok()) {
        fail(runtime, "The picture list " + list + " could not be read.");
        return false;
    }
    const auto sequence = std::find_if(
        parsed.sequences.begin(),
        parsed.sequences.end(),
        [&](const oa::formats::tsf::Sequence& each) {
            return same_name(each.name, named.sequence.text);
        }
    );
    if (sequence == parsed.sequences.end() || named.frame < 0 ||
        static_cast<std::size_t>(named.frame) >= sequence->frames.size() ||
        sequence->frames[static_cast<std::size_t>(named.frame)].layers.empty()) {
        fail(runtime, "The picture list " + list + " does not hold the main menu's picture.");
        return false;
    }
    for (const auto& layer : sequence->frames[static_cast<std::size_t>(named.frame)].layers)
        if (!draw_layer(runtime, layer, list, root.x, root.y))
            return false;
    return true;
}

void draw_pixel(void* context, int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    auto& frame = *static_cast<Frame*>(context);
    if (x >= 0 && x < frame.width() && y >= 0 && y < frame.height())
        frame.pixels()[static_cast<std::ptrdiff_t>(y) * frame.stride() + x] =
            present::palette::pack_opaque(r, g, b);
}

bool setup_visible(const Runtime& runtime) {
    return runtime.skirmish || runtime.caller;
}

bool main_buttons_visible(const Runtime& runtime) {
    return runtime.main_menu_visible() && !setup_visible(runtime);
}

} // namespace runtime_calls

namespace {

/// Tints the selected game behind the two captions, within the visible rows.
void draw_game_selection(Frame& frame, const formats::gui::Widget& box) {
    if (box.children.empty() || box.selection < box.first_row || box.selection > box.last_row)
        return;
    const int height = box.children.front().height;
    const int top = box.y + (box.selection - box.first_row) * height;
    if (top < box.y || top + height > box.y + box.height)
        return;
    // Older lists use the selection brush from gui_list_box_stream_read.
    constexpr int defaults[] = {158, 110, 45, 75};
    const auto* colour = box.selected_colour.kind == 3 ? box.selected_colour.component : defaults;
    const int32_t mark[]{colour[0], colour[1], colour[2], colour[3]};
    fill_rectangle(frame, box.x, top, box.width, height, mark);
}

/// Paints the playback menu's settings mark over the composed battle.
void paint_playback_marks(Frame& frame) {
    for (const auto& mark : battle_screens::replay_marks()) {
        const int left = std::max(0, mark.x);
        const int top = std::max(0, mark.y);
        const int right = std::min(frame.width(), mark.x + mark.width);
        const int bottom = std::min(frame.height(), mark.y + mark.height);
        const uint16_t colour = present::palette::pack_opaque(mark.red, mark.green, mark.blue);
        for (int y = top; y < bottom; ++y) {
            auto* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
            for (int x = left; x < right; ++x) {
                const bool edge = x == mark.x || y == mark.y || x == mark.x + mark.width - 1 ||
                                  y == mark.y + mark.height - 1;
                if (mark.filled || edge)
                    row[x] = colour;
            }
        }
    }
}

/// Drains a sample to grey. Diplomacy's disabled frame is the same gold eagle
/// as its enabled frame, so it is drawn grey beside Control's grey crown.
uint16_t grey_sample(uint16_t pixel) {
    if (pixel == present::palette::transparent_sample)
        return pixel;
    const auto channel = [](uint16_t sample, int shift) {
        const int five = (sample >> shift) & 31;
        return (five << 3) | (five >> 2);
    };
    const int red = channel(pixel, 10);
    const int green = channel(pixel, 5);
    const int blue = channel(pixel, 0);
    const int luma = (red * 30 + green * 59 + blue * 11) / 100 * 2 / 3;
    const auto grey = static_cast<uint8_t>(std::clamp(luma, 0, 255));
    return present::palette::pack_opaque(grey, grey, grey);
}

/// Draws Diplomacy's disabled frame in grey. Control already has a grey crown.
bool grey_diplomacy(Runtime& runtime, const oa::formats::gui::Widget& shown) {
    const auto diplomacy = std::ranges::find_if(shown.children, [](const auto& child) {
        return same_name(child.name.text, "Diplomacy");
    });
    if (diplomacy == shown.children.end() || diplomacy->state != 0 || diplomacy->frames.empty() ||
        static_cast<std::size_t>(diplomacy->state) >= diplomacy->frames.size())
        return true;
    const auto& named = diplomacy->frames[static_cast<std::size_t>(diplomacy->state)];
    const std::string file = std::string(kPictureFolder) + named.gaf.text;
    const auto bytes = runtime.store->read_if_present(file);
    if (!bytes) {
        fail(runtime, "The picture " + file + " is not in this installation.");
        return false;
    }
    auto parsed = gaf::parse(
        bytes->bytes, gaf::PixelData::decoded, static_cast<uint16_t>(65535), gaf::Game::kingdoms
    );
    if (!parsed.ok()) {
        fail(runtime, "The picture " + file + " could not be read.");
        return false;
    }
    const auto& archive = *parsed.archive;
    const auto sequence = std::ranges::find_if(archive.sequences, [&](const auto& each) {
        return same_name(each.name, named.sequence.text);
    });
    const gaf::Frame* chosen =
        sequence == archive.sequences.end() ? nullptr : gaf::frame_at(&*sequence, named.frame);
    if (chosen == nullptr) {
        fail(runtime, "The picture " + file + " has no disabled diplomacy frame.");
        return false;
    }
    const auto rendered = gaf::render_normal(*chosen);
    if (!rendered.ok()) {
        fail(runtime, "The picture " + file + " could not be drawn.");
        return false;
    }
    const auto colours = fnt::picture_palette(*runtime.store, file);
    if (!colours) {
        fail(runtime, "The picture " + file + " has no colours in this installation.");
        return false;
    }
    const auto& drawn = *rendered.frame;
    std::vector<uint8_t> indices(drawn.pixels.begin(), drawn.pixels.end());
    present::palette::IndexedPicture source{};
    source.width = drawn.width;
    source.height = drawn.height;
    source.key = drawn.transparency_index;
    source.indices = indices.data();
    source.bytes = static_cast<int32_t>(indices.size());
    Frame picture(drawn.width, drawn.height);
    present::palette::expand_interface(source, *colours, picture, 0, 0, nullptr);
    // The corners outside the medallion are the parchment. Greying them paints
    // a square the other buttons do not have.
    const int centre_x = drawn.width / 2;
    const int centre_y = drawn.height / 2;
    const int radius = std::min(drawn.width, drawn.height) / 2;
    const int limit = radius * radius;
    const int stride = picture.stride();
    auto* samples = picture.pixels();
    for (int y = 0; y < drawn.height; ++y) {
        for (int x = 0; x < drawn.width; ++x) {
            const int dx = x - centre_x;
            const int dy = y - centre_y;
            if (dx * dx + dy * dy > limit)
                continue;
            auto& pixel = samples[y * stride + x];
            pixel = grey_sample(pixel);
        }
    }
    oa::present::drawing::copy_surface_keyed(
        output::FrameAccess{},
        *runtime.composed,
        picture,
        diplomacy->x - drawn.origin_x,
        diplomacy->y - drawn.origin_y,
        present::palette::transparent_sample
    );
    return true;
}

/// Draws "OA" after the settings mark. The mark is painted over the menu, so
/// a caption drawn with the buttons would sit under the fill.
bool paint_playback_caption(Runtime& runtime) {
    const auto marks = battle_screens::replay_marks();
    if (marks.empty() || !runtime.composed)
        return true;
    const auto& spot = marks.front();
    // kingdoms/flow/design/design.json places the caption five rows down.
    constexpr int32_t text_row = 5;
    constexpr int design_red = 214;
    constexpr int design_green = 172;
    constexpr int design_blue = 66;
    Frame& frame = *runtime.composed;
    const int count = frame.pixel_count();
    const std::vector<uint16_t> before(frame.pixels(), frame.pixels() + count);
    const int32_t slot = runtime.pictures.load_face(*runtime.store, frame, "lombardic (cd).gaf");
    if (slot < 0) {
        fail(runtime, "The playback menu has no caption font.");
        return false;
    }
    int32_t run = 0;
    int32_t pitch = 0;
    fonts::gui_measure_font_text(
        runtime.pictures.font_handler(), runtime.pictures.font_store(), run, pitch, slot, "OA"
    );
    // Both letters are wider than the square. Centre them on it and keep the
    // pair: a box exactly as wide as the pair drops the last letter.
    const int32_t span = run > 0 ? run + 1 : spot.width;
    const int32_t left = spot.x + spot.width / 2 - run / 2;
    const int32_t height =
        pitch > 0 ? pitch : fonts::font_height(runtime.pictures.font_handler(), slot);
    const auto problem = runtime.pictures.draw_caption(
        *runtime.store,
        frame,
        slot,
        left,
        spot.y + text_row,
        span,
        height > 0 ? height : spot.height,
        "OA"
    );
    if (!problem.empty()) {
        fail(runtime, problem);
        return false;
    }
    auto* pixels = frame.pixels();
    const auto channel = [](uint16_t sample, int shift) {
        const int five = (sample >> shift) & 31;
        return (five << 3) | (five >> 2);
    };
    int brightest = 1;
    for (int index = 0; index < count; ++index) {
        if (pixels[index] == before[static_cast<size_t>(index)])
            continue;
        const int red = channel(pixels[index], 10);
        const int green = channel(pixels[index], 5);
        const int blue = channel(pixels[index], 0);
        brightest = std::max(brightest, (red * 30 + green * 59 + blue * 11) / 100);
    }
    for (int index = 0; index < count; ++index) {
        if (pixels[index] == before[static_cast<size_t>(index)])
            continue;
        const int red = channel(pixels[index], 10);
        const int green = channel(pixels[index], 5);
        const int blue = channel(pixels[index], 0);
        const int luma = (red * 30 + green * 59 + blue * 11) / 100;
        const auto ink = [&](int design) {
            return static_cast<uint8_t>(std::clamp(design * luma / brightest, 0, 255));
        };
        pixels[index] =
            present::palette::pack_opaque(ink(design_red), ink(design_green), ink(design_blue));
    }
    return true;
}

} // namespace

namespace runtime_calls {

bool compose_menu(Runtime& runtime) {
    runtime.window_dialog.shown = false;
    // A message box keeps the previous picture. A setup dialog uses the same
    // slot for the room under it, and that room is drawn below.
    if (runtime.requester && runtime.behind_dialog) {
        oa::formats::gui::Widget shown = runtime.message_box.root;
        for (std::size_t index = 0; index < shown.children.size(); ++index)
            shown.children[index].state = runtime.menu->state(index);
        runtime.menu->apply_help(shown, runtime.menu->help_text());
        runtime.composed = *runtime.behind_dialog;
        // The box's half-black brush covers the whole desktop once. Always
        // shade the fresh copy, so hovering a button cannot darken it again.
        auto& frame = *runtime.composed;
        constexpr uint16_t black = 0x8000;
        present::blit::Draw fill{};
        fill.dest_right = frame.width();
        fill.dest_bottom = frame.height();
        fill.blend = present::blit::Blend::average;
        present::blit::scale_picture(frame, {1, 1, &black}, fill);
        auto problem = draw_panel(*runtime.store, shown, *runtime.composed, runtime.pictures);
        if (!problem.empty()) {
            fail(runtime, std::move(problem));
            return false;
        }
        auto drawn = draw_controls(
            *runtime.store,
            shown,
            *runtime.composed,
            runtime.pictures,
            runtime.version,
            runtime.menu.get()
        );
        if (!drawn.problem.empty()) {
            fail(runtime, std::move(drawn.problem));
            return false;
        }
        return true;
    }
    if (runtime.match) {
        auto shown = runtime.match->view();
        if (shown.kind == formats::gui::Kind::static_widget) {
            runtime.composed = runtime.frozen;
            formats::gui::Widget overlay;
            overlay.children.push_back(std::move(shown));
            shown = std::move(overlay);
        } else {
            runtime.composed.emplace(runtime.screen.width, runtime.screen.height);
            auto problem = draw_panel(*runtime.store, shown, *runtime.composed, runtime.pictures);
            if (!problem.empty()) {
                fail(runtime, std::move(problem));
                return false;
            }
        }
        auto drawn = draw_controls(
            *runtime.store, shown, *runtime.composed, runtime.pictures, runtime.version
        );
        if (!drawn.problem.empty())
            fail(runtime, std::move(drawn.problem));
        return runtime.problem.empty();
    }
    if (runtime.story)
        return compose_adventure(runtime) && draw_chooser(runtime, *runtime.composed);
    if (runtime.opponents) {
        runtime.composed = *runtime.background_frame;
        const auto panels = runtime.opponents->panels();
        for (const auto& source : panels) {
            auto panel = source;
            // Embedded pages can have controls over their parent's picture.
            if (panel.state >= 0 && static_cast<std::size_t>(panel.state) < panel.frames.size() &&
                !panel.frames[panel.state].gaf.text.empty()) {
                auto problem =
                    draw_panel(*runtime.store, panel, *runtime.composed, runtime.pictures);
                if (!problem.empty()) {
                    fail(runtime, std::move(problem));
                    return false;
                }
            }
            runtime.opponents->draw_pictures(source, *runtime.composed, true);
            using formats::gui::Kind;
            for (auto& w : panel.children) {
                if (w.kind == Kind::list_box && !w.children.empty()) {
                    std::erase_if(w.children, [&](const auto& row) {
                        return row.y < w.y || row.y + row.height > w.y + w.height;
                    });
                    // The room's chat keeps its selection on the newest line, unshaded.
                    if (w.name.text != "UserChat")
                        draw_game_selection(*runtime.composed, w);
                    auto cells =
                        draw_controls(*runtime.store, w, *runtime.composed, runtime.pictures);
                    if (!cells.problem.empty()) {
                        fail(runtime, std::move(cells.problem));
                        return false;
                    }
                }
                if (w.kind == Kind::single_edit || w.kind == Kind::edit_box) {
                    // A War Room line starts at the left, where its caret is
                    // measured from, and a box of several lines at its top left.
                    const bool from_left = runtime.opponents->in_war_room();
                    const bool one_line = w.kind == Kind::single_edit;
                    w.kind = Kind::static_widget;
                    w.text_colour = {};
                    if (w.font.name.text.empty())
                        w.font.name.text = "lombardic (cd).gaf";
                    if (w.state >= 0 && w.state < formats::gui::limit::states) {
                        w.texts.resize(static_cast<std::size_t>(w.state) + 1);
                        set_hover_text(w.texts.back(), runtime.opponents->shown_text(w));
                        constexpr int32_t left = 1, top = 4, wrapped = 0x10;
                        if (from_left)
                            w.texts.back().alignment = one_line ? left : left | top | wrapped;
                    }
                } else if (
                    w.kind == Kind::check_box || w.kind == Kind::radio_button ||
                    w.kind == Kind::scroll_button || w.kind == Kind::slider ||
                    w.kind == Kind::stage_button
                )
                    w.kind = Kind::button;
            }
            auto drawn = draw_controls(*runtime.store, panel, *runtime.composed, runtime.pictures);
            if (!drawn.problem.empty()) {
                fail(runtime, std::move(drawn.problem));
                return false;
            }
            if (&source == &panels.front())
                runtime.opponents->draw(*runtime.composed);
            runtime.opponents->draw_pictures(source, *runtime.composed);
        }
        return true;
    }
    // A battle dialog owns the menu until the match resumes. The setup panel
    // stays loaded behind it and has a different control count. A main-menu
    // destination draws the panel that choice opened.
    const bool battle_dialog = runtime.paused != nullptr;
    oa::formats::gui::Widget shown = battle_dialog ? runtime.panel_root
                                     : runtime.destination != menu::Destination::none
                                         ? *runtime.panels->root
                                     : runtime.skirmish     ? runtime.skirmish->panel()
                                     : runtime.caller       ? *runtime.caller
                                     : runtime.covered_menu ? runtime.panel_root
                                                            : runtime.root;
    for (std::size_t index = 0; index < shown.children.size(); ++index)
        shown.children[index].state = runtime.menu->state(index);
    // The held slider keeps its own faces.
    if (runtime.units_held)
        for (const auto& part : runtime.units_held->widgets)
            shown.children.at(static_cast<std::size_t>(&part - runtime.panel_root.children.data()))
                .state = part.state;
    const auto help = !battle_dialog && setup_visible(runtime)
                          ? runtime.menu->help_text()
                          : runtime.overlay.help_text(runtime.menu->help_text());
    runtime.menu->apply_help(shown, help);
    runtime.composed = runtime.paused           ? runtime.paused->background
                       : runtime.lan_background ? *runtime.lan_background
                                                : *runtime.background_frame;
    if (!battle_dialog && runtime.skirmish && runtime.behind_dialog) {
        runtime.composed = *runtime.behind_dialog;
        constexpr uint16_t black = 0x8000;
        present::blit::Draw shade{};
        shade.dest_right = runtime.composed->width();
        shade.dest_bottom = runtime.composed->height();
        shade.blend = present::blit::Blend::average;
        present::blit::scale_picture(*runtime.composed, {1, 1, &black}, shade);
    }
    if (runtime.covered_menu || battle_dialog || setup_visible(runtime)) {
        auto problem = draw_panel(*runtime.store, shown, *runtime.composed, runtime.pictures);
        if (!problem.empty()) {
            fail(runtime, std::move(problem));
            return false;
        }
    }
    if (!battle_dialog && setup_visible(runtime)) {
        if (runtime.skirmish)
            runtime.skirmish->draw(*runtime.composed);
        using Kind = oa::formats::gui::Kind;
        for (auto& child : shown.children) {
            // Faces with their own caption use the same font layout as a label.
            if (!child.font.name.text.empty() && child.name.text != "PlayerColor")
                child.kind = Kind::static_widget;
            else
                child.kind = Kind::window;
        }
    }
    if (runtime.in_setup || runtime.choosing_map()) {
        auto& frame = *runtime.composed;
        const auto& choices = runtime.map_list;
        const auto name = runtime.choosing_map() ? "MapName" : "MapNameTemplate";
        int32_t row = choices.first_visible;
        for (const auto& field : shown.children) {
            if (!same_name(field.name.text, name) || row++ != choices.selection)
                continue;
            highlight_row(frame, choices.window.left, choices.window.width, field);
        }
    }
    const bool chatting = !battle_dialog && runtime.online_room_open();
    const auto lines = chatting ? runtime.room_chat.rows(shown) : formats::gui::Widget{};
    auto drawn = draw_controls(
        *runtime.store,
        shown,
        *runtime.composed,
        runtime.pictures,
        runtime.version,
        runtime.menu.get()
    );
    if (chatting && drawn.problem.empty())
        drawn = draw_controls(*runtime.store, lines, *runtime.composed, runtime.pictures);
    if (!drawn.problem.empty()) {
        fail(runtime, std::move(drawn.problem));
        return false;
    }
    if (runtime.options_dialog) {
        auto& frame = *runtime.composed;
        const uint16_t black = present::palette::pack_opaque(0, 0, 0);
        present::blit::Draw shade{};
        shade.dest_right = frame.width();
        shade.dest_bottom = frame.height();
        shade.blend = present::blit::Blend::average;
        present::blit::scale_picture(frame, {1, 1, &black}, shade);
        auto controls = draw_controls(
            *runtime.store, runtime.options_dialog->drawing(), *runtime.composed, runtime.pictures
        );
        if (!controls.problem.empty()) {
            fail(runtime, std::move(controls.problem));
            return false;
        }
        if (!runtime.overlay.modal())
            return true;
    }
    if (runtime.map_picture) {
        for (const auto& field : shown.children)
            if (same_name(field.name.text, "MapView"))
                runtime.map_picture->draw(*runtime.composed, field);
    }
    if (!draw_chooser(runtime, *runtime.composed))
        return false;
    if (!battle_dialog && (setup_visible(runtime) || runtime.in_setup || runtime.in_multiplayer) &&
        !runtime.overlay.modal())
        return true;
    if (!runtime.chooser && runtime.destination == menu::Destination::none)
        draw_overlay(runtime, *runtime.composed);
    if (runtime.playback_menu && runtime.dialog == Destination::pause) {
        if (!grey_diplomacy(runtime, shown))
            return false;
        paint_playback_marks(*runtime.composed);
        if (!paint_playback_caption(runtime))
            return false;
    }
    return true;
}

} // namespace runtime_calls

namespace {

/// Input scripts advance on the same 16 ms cadence on a headless host
/// and in a window. A live player follows the platform clock.
uint32_t movie_time(const Runtime& runtime) {
    return runtime.script.steps.empty()
               ? oa::platform::tick_ms()
               : static_cast<uint32_t>(runtime.frames_drawn) * kFrameWaitMs;
}

} // namespace

namespace runtime_calls {

void release_menu_pictures(Runtime& runtime) {
    runtime.hover.release();
    runtime.pictures.release_pictures();
}

const Frame* cursor_picture(Runtime& runtime) {
    auto& cursor = runtime.window_dialog.cursor;
    if (cursor)
        return &*cursor;
    constexpr int side = 64;
    constexpr int centre = side / 2;
    Frame drawn(side, side);
    std::fill_n(drawn.pixels(), drawn.stride() * side, present::palette::transparent_sample);
    auto error = draw_cursor(*runtime.store, drawn, centre, centre, runtime.pictures);
    if (!error.empty()) {
        fail(runtime, std::move(error));
        return nullptr;
    }
    return &cursor.emplace(std::move(drawn));
}

bool draw_pointer(Runtime& runtime) {
    runtime.frame = *runtime.composed;
    runtime.changed = true;
    if (!runtime.display.visible) {
        runtime.hover.reset();
        return true;
    }
    // Movie-button figures belong to the uncovered main menu. A dialog, a
    // campaign or the options screen draws its own picture.
    const bool hover_menu = !runtime.demo && !runtime.covered_menu && !runtime.overlay.modal() &&
                            !runtime.options_dialog && !runtime.story;
    // The campaign book does not return to the menu until it closes: its clips go.
    if (runtime.story)
        runtime.hover.release();
    else if (!hover_menu)
        runtime.hover.reset();
    else
        runtime.hover.draw(*runtime.frame, runtime.menu->hover_name(), movie_time(runtime));
    const bool system = runtime.options_dialog ? runtime.options_dialog->hardware_cursor()
                                               : runtime.hardware_cursor;
    if (runtime.window && system != runtime.system_pointer) {
        if (system) {
            const Frame* cursor = cursor_picture(runtime);
            if (cursor == nullptr)
                return false;
            runtime.system_pointer = runtime.window->show_cursor(cursor);
        } else {
            runtime.window->show_cursor(nullptr);
            runtime.system_pointer = false;
        }
    }
    if (runtime.system_pointer) {
        runtime.changed = true;
        return true;
    }
    if (runtime.story && (runtime.story->journal.screen == Screen::movie ||
                          runtime.story->journal.screen == Screen::loading))
        return true;
    // The window draws the cursor over its dialog.
    if (runtime.window_dialog.shown)
        return cursor_picture(runtime) != nullptr;
    std::string problem = draw_cursor(
        *runtime.store,
        *runtime.frame,
        runtime.menu->pointer_x(),
        runtime.menu->pointer_y(),
        runtime.pictures
    );
    if (!problem.empty()) {
        fail(runtime, std::move(problem));
        return false;
    }
    return true;
}

} // namespace runtime_calls

namespace {

/// Paints the touch or pad overlay into the battle frame, and into the ground
/// picture when that picture is what a headless snapshot writes.
void paint_touch_overlay(Runtime& runtime) {
    auto& frame = *runtime.frame;
    auto& picture = runtime.ground.pixels;
    const auto wide = static_cast<std::size_t>(frame.width());
    const auto high = static_cast<std::size_t>(frame.height());
    const bool same = picture.size() == wide * high;
    oa::kingdoms::ui::touch::paint_frame(
        runtime.touch,
        frame.pixels(),
        frame.width(),
        frame.height(),
        frame.stride(),
        same ? picture.data() : nullptr,
        same ? static_cast<int>(picture.size()) : 0
    );
}

/// Draws the overlay's dialog again when it changed, and says where the
/// window puts it and the pointer.
DialogLayer window_layer(Runtime& runtime) {
    auto& dialog = runtime.window_dialog;
    const auto& overlay = runtime.overlay;
    if (dialog.revision != overlay.revision()) {
        dialog.picture = overlay.draw_dialog();
        dialog.revision = overlay.revision();
    }
    const bool playing = runtime.showing_battle;
    return {
        .pixels = &dialog.picture,
        .at = {overlay.place().x, overlay.place().y},
        .revision = dialog.revision,
        .cursor = !runtime.system_pointer && dialog.cursor ? &*dialog.cursor : nullptr,
        .pointer = {
            playing ? runtime.battle_x : runtime.menu->pointer_x(),
            playing ? runtime.battle_y : runtime.menu->pointer_y()
        }
    };
}

} // namespace

namespace runtime_calls {

bool step_game(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (auto* pace = live_pace(runtime))
        pace->sample();
    if (!runtime.showing_battle || !runtime.battle)
        return true;
    runtime.window_dialog.shown = false;
    // QUEUE, ADD and FORCE change the pointer for the events just handled.
    // The battle picture reads Shift while it draws, and that path still has
    // no order-mark hook, so the latch must be up before the picture runs.
    // Only what the overlay held is let go: a Shift on the keyboard stays down.
    if (runtime.touch_modifiers_held) {
        set_battle_modifiers(*runtime.battle, false, false, false);
        runtime.touch_modifiers_held = false;
    }
    std::optional<bool> skirmish_result;
    auto& result = runtime.story ? runtime.story->victory : skirmish_result;
    if (!battle_camera_ready(*runtime.battle))
        set_battle_camera(
            *runtime.battle, read_camera_choices(runtime.preferences_file, runtime.user_folder)
        );
    auto problem = step_battle(
        *runtime.battle, result, *runtime.store, *runtime.frame, runtime.headless, runtime.pending
    );
    if (!problem.empty() && runtime.in_room &&
        (runtime.war_room_launch_active || !runtime.headless)) {
        // A launched battle whose other player went away ends where every
        // launched battle ends, so its route is removed with its room.
        if (runtime.war_room_launch_active) {
            if (!return_from_battle(runtime)) {
                runtime.failed = true;
                return false;
            }
            if (!compose_menu(runtime) || !draw_pointer(runtime)) {
                runtime.failed = true;
                return false;
            }
            return true;
        }
        release_battle(runtime);
        if (connection_error(runtime, std::move(problem)) && compose_menu(runtime) &&
            draw_pointer(runtime))
            return true;
        runtime.failed = true;
        return false;
    }
    // The recording failed, not the game: the list shows why.
    if (!problem.empty() && runtime.recordings)
        return stop_watching(runtime, std::move(problem));
    if (problem.empty() && !result) {
        if (runtime.battle && !battle_menu_open(*runtime.battle) &&
            (runtime.touch_finger || runtime.touch_pad))
            paint_touch_overlay(runtime);
        if (runtime.chooser) {
            if (!draw_chooser(runtime, *runtime.frame)) {
                runtime.failed = true;
                return false;
            }
        } else if (battle_menu_open(*runtime.battle)) {
            draw_overlay(runtime, *runtime.frame);
        }
        if (runtime.window_dialog.shown) {
            // The window draws the cursor over its dialog.
            if (cursor_picture(runtime) == nullptr) {
                runtime.failed = true;
                return false;
            }
        } else if (runtime.window)
            problem = draw_cursor(
                *runtime.store,
                *runtime.frame,
                runtime.battle_x,
                runtime.battle_y,
                runtime.pictures,
                runtime.overlay.modal() ? cursor_sequence : battle_cursor(*runtime.battle),
                runtime.overlay.modal() ? 0 : battle_cursor_frame(*runtime.battle)
            );
    }
    if (!problem.empty()) {
        fail(runtime, std::move(problem));
        runtime.failed = true;
        return false;
    }
    if (!result)
        return true;
    if (runtime.in_room) {
        if (!return_from_battle(runtime)) {
            runtime.failed = true;
            return false;
        }
    } else {
        const auto finish = take_battle_finish(*runtime.battle);
        finish.desktop->move_pointer(runtime.battle_x, runtime.battle_y);
        runtime.showing_battle = false;
        runtime.in_setup = false;
        runtime.sound->menu();
        runtime.ground.pixels.clear();
        runtime.covered_menu.reset();
        begin_finish(runtime, finish);
    }
    if (!compose_menu(runtime) || !draw_pointer(runtime)) {
        runtime.failed = true;
        return false;
    }
    return true;
}

void produce_frame(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (!runtime.reported) {
        write_report(runtime);
        runtime.reported = true;
    }
    note_pack_help(runtime);
    write_pending(runtime);
    ++runtime.frames_drawn;
    if (runtime.window) {
        // A window's snapshot is read back on the last of the frames asked
        // for, which a run with a window and a snapshot is always given.
        const bool last = runtime.frames_drawn == runtime.frame_limit;
        const std::filesystem::path* snapshot =
            runtime.snapshot.empty() ? nullptr : &runtime.snapshot;
        runtime.window->configure(window_display(runtime));
        std::optional<DialogLayer> dialog;
        if (runtime.window_dialog.shown && runtime.overlay.dialog_open())
            dialog = window_layer(runtime);
        runtime.window->present(
            *runtime.frame, runtime.changed, last ? snapshot : nullptr, dialog ? &*dialog : nullptr
        );
        if (!main_buttons_visible(runtime) || runtime.options_dialog)
            runtime.window->read_menu({}, -1);
        else
            runtime.window->read_menu(runtime.overlay.controls(), runtime.overlay.screen().focus);
        runtime.changed = false;
    }
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
