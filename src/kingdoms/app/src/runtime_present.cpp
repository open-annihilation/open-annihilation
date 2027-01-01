// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Composing the menu frame: the installation's layers, the background and
// its controls, the diplomacy and playback captions, the pointer's cursor
// drawn last, and the step and present the shell calls each frame.

#include "runtime_calls.hpp"

#include "match_setup.hpp"

#include "oa/app/shell/hardware_cursor.hpp"
#include "oa/base/game_loop.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"
#include "oa/present/drawing/caption_layout.hpp"
#include "oa/present/output.hpp"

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
    // Older lists have no colour of their own and use this one.
    std::array<int32_t, 4> mark{158, 110, 45, 75};
    if (box.selected_colour.kind == 3)
        std::ranges::copy(box.selected_colour.component, mark.begin());
    fill_brush(frame, box.x, top, box.width, height, mark);
}

/// Draws a hint on a dark patch beside the control it describes.
///
/// @param[in,out] runtime the run, with the frame being composed
/// @param hint the words, in the player's language
/// @param opening the stage reached by a hint that grows from its control
/// @return false when the words cannot be drawn
bool draw_hint(
    Runtime& runtime, const multiplayer::Hint& hint, multiplayer::HintOpening opening = {}
) {
    constexpr int32_t gap_x = 30, gap_y = 50, row = 17, row_room = 18, padding = 5;
    constexpr int32_t text_inset = 20, indent = 10, text_x = 6, text_y = 3, left = 1;
    const int32_t opacity = opening.opacity();
    const std::array<int32_t, 4> patch{0, 0, 0, opacity}, edge{99, 82, 66, opacity};
    auto& frame = *runtime.composed;
    const int32_t across =
        hint.x + gap_x + hint.width < frame.width() ? gap_x : -gap_x - hint.width;
    const int32_t x = hint.x + opening.distance(across);
    const int32_t y = hint.y - opening.distance(gap_y);
    formats::gui::Widget words;
    // Every line after the first stands further in, and keeps as much free on its right.
    std::string rest = hint.text;
    while (!rest.empty()) {
        auto& line = words.children.emplace_back();
        const bool first = words.children.size() == 1;
        line.kind = formats::gui::Kind::static_widget;
        line.enabled = 1;
        line.font.name.text = "b_times new roman (100).gaf";
        line.width = hint.width - text_inset - (first ? 0 : 2 * indent);
        line.height = row;
        line.x = x + text_x + (first ? 0 : indent);
        line.y = y + text_y + static_cast<int32_t>(words.children.size() - 1) * row;
        wrap_caption(*runtime.store, frame, runtime.pictures, line, rest);
        const auto end = rest.find('\n');
        auto& caption = line.texts.emplace_back();
        caption.alignment = left;
        caption.text.text = rest.substr(0, end);
        caption.text.length = static_cast<int32_t>(caption.text.text.size());
        rest = end == std::string::npos ? std::string{} : rest.substr(end + 1);
        std::ranges::replace(rest, '\n', ' ');
    }
    const int32_t height =
        opening.distance(static_cast<int32_t>(words.children.size()) * row_room + padding);
    const int32_t width = opening.distance(hint.width);
    fill_brush(frame, x, y, width, height, patch);
    if (opening.tick >= multiplayer::HintOpening::growth) {
        auto drawn = draw_controls(*runtime.store, words, frame, runtime.pictures);
        if (!drawn.problem.empty())
            fail(runtime, std::move(drawn.problem));
        if (opacity < multiplayer::HintOpening::shade)
            fill_brush(
                frame, x, y, width, height, {0, 0, 0, multiplayer::HintOpening::shade - opacity}
            );
    }
    fill_brush(frame, x, y, width, 1, edge);
    fill_brush(frame, x, y + height, width + 1, 1, edge);
    fill_brush(frame, x, y + 1, 1, height - 1, edge);
    fill_brush(frame, x + width, y, 1, height, edge);
    return runtime.problem.empty();
}

/// Draws the visible rows of the profile entry around its caret. A newly
/// received biography has the caret at its end even before it takes focus.
bool draw_biography(Runtime& runtime, formats::gui::Widget& box) {
    namespace drawing = oa::present::drawing;
    constexpr int32_t pitch = 17, left = 1, top = 4;
    const int32_t room = box.width - 2 * box.inset;
    if (room <= 0 || box.height <= pitch)
        return true;
    const auto& text = box.edit_text.text;
    auto& frame = *runtime.composed;
    // The editor measures each letter separately, without kerning pairs.
    const auto glyphs =
        runtime.pictures.character_ends(*runtime.store, frame, box.font.name.text, text);
    std::vector<drawing::CaptionRow> rows;
    // Look ahead through the space after the word, but at most half a box
    // ahead in a long word. A line that exactly fills the room breaks too.
    std::size_t first_byte = 0;
    int32_t start = 0;
    for (std::size_t i = 0; i < glyphs.size(); ++i) {
        const auto before = i == 0 ? 0 : glyphs[i - 1].end;
        auto end = i;
        while (end + 1 < glyphs.size() && text[glyphs[end].offset] != ' ' &&
               glyphs[end].end - before < box.width / 2)
            ++end;
        if (glyphs[end].end - start >= room && glyphs[i].offset != first_byte) {
            rows.push_back({first_byte, glyphs[i].offset - first_byte});
            first_byte = glyphs[i].offset;
            start = before;
        }
    }
    rows.push_back({first_byte, text.size() - first_byte});
    const auto caret = runtime.opponents->caret_in(box);
    if (caret)
        box.caret = static_cast<int32_t>(*caret);
    const auto at = static_cast<std::size_t>(box.caret);
    std::size_t current = 0;
    while (current + 1 < rows.size() && rows[current + 1].offset <= at)
        ++current;
    const auto count = static_cast<std::size_t>((box.height - 1) / pitch);
    // Move the view only when the caret crosses its top or bottom edge.
    const auto earliest = current + 1 > count ? current + 1 - count : 0;
    const auto first = std::clamp(static_cast<std::size_t>(box.first_row), earliest, current);
    box.first_row = static_cast<int32_t>(first);
    formats::gui::Widget visible;
    for (auto i = first; i < rows.size() && i < first + count; ++i) {
        auto& line = visible.children.emplace_back();
        line.kind = formats::gui::Kind::static_widget;
        line.enabled = 1;
        line.font = box.font;
        line.x = box.x + box.inset;
        line.y = box.y + static_cast<int32_t>(i - first) * pitch;
        line.width = box.width - box.inset;
        line.height = pitch;
        auto& caption = line.texts.emplace_back();
        caption.alignment = left | top;
        caption.text.text = text.substr(rows[i].offset, rows[i].bytes);
        caption.text.length = static_cast<int32_t>(rows[i].bytes);
    }
    auto drawn = draw_controls(*runtime.store, visible, frame, runtime.pictures);
    if (!drawn.problem.empty()) {
        fail(runtime, std::move(drawn.problem));
        return false;
    }
    if (caret) {
        const auto& line = visible.children[current - first];
        const auto& words = line.texts.front().text.text;
        const auto width = runtime.pictures.text_width(
            *runtime.store, frame, line.font.name.text, words.substr(0, at - rows[current].offset)
        );
        constexpr int32_t caret_width = 2, caret_height = 12;
        constexpr std::array<int32_t, 4> grey{192, 192, 192, 255};
        const auto x = line.x + std::min(width, line.width - caret_width);
        fill_brush(frame, x, line.y, caret_width, caret_height, grey);
    }
    return true;
}

/// Draws the rows of a list box that are in view.
///
/// @param[in,out] runtime the run, with the frame being composed
/// @param[in,out] box the list box, which loses its rows out of view
/// @return false when a row cannot be drawn
bool draw_list_rows(Runtime& runtime, formats::gui::Widget& box) {
    if (box.children.empty())
        return true;
    std::erase_if(box.children, [&](const auto& row) {
        return row.y < box.y || row.y + row.height > box.y + box.height;
    });
    // The room's chat keeps its selection on the newest line, unshaded.
    if (box.name.text != "UserChat")
        draw_game_selection(*runtime.composed, box);
    auto cells = draw_controls(*runtime.store, box, *runtime.composed, runtime.pictures);
    if (!cells.problem.empty())
        fail(runtime, std::move(cells.problem));
    return runtime.problem.empty();
}

/// Drains a sample to grey. Diplomacy's disabled frame is the same gold eagle
/// as its enabled frame, so it is drawn grey beside Control's grey crown.
uint16_t grey_sample(uint16_t pixel) {
    if (pixel == present::palette::transparent_sample)
        return pixel;
    const auto channel = [](uint16_t sample, int shift) {
        return static_cast<int>(oa::present::output::widen_five_bits((sample >> shift) & 31u));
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

} // namespace

namespace runtime_calls {

bool compose_menu(Runtime& runtime) {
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
        // A battle whose menu was open is dark already.
        if (!runtime.paused || !runtime.paused->dimmed ||
            runtime.paused->menu != runtime.requester) {
            auto& frame = *runtime.composed;
            constexpr uint16_t black = 0x8000;
            present::blit::Draw fill{};
            fill.dest_right = frame.width();
            fill.dest_bottom = frame.height();
            fill.blend = present::blit::Blend::average;
            // Over the campaign's names only that box darkens: the book behind it already has.
            if (runtime.story &&
                runtime.story->journal.screen == ui::screens_campaign::Screen::choice) {
                const auto& names = runtime.panel_root;
                fill.dest_x = names.x;
                fill.dest_y = names.y;
                fill.dest_right = names.x + names.width;
                fill.dest_bottom = names.y + names.height;
            }
            present::blit::scale_picture(frame, {1, 1, &black}, fill);
        }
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
        const auto panels = runtime.opponents->panels_for_drawing();
        const auto* front = runtime.opponents->front_box();
        for (auto& source : panels) {
            auto panel = source;
            if (const auto behind = runtime.opponents->backdrop(source)) {
                auto problem =
                    draw_panel(*runtime.store, *behind, *runtime.composed, runtime.pictures);
                if (!problem.empty()) {
                    fail(runtime, std::move(problem));
                    return false;
                }
            }
            if (&source == front)
                dim_frame(*runtime.composed);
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
            const bool war_room = runtime.opponents->in_war_room();
            for (std::size_t index = 0; index < panel.children.size(); ++index) {
                auto& w = panel.children[index];
                if (w.name.text == "HelpText")
                    fit_help_line(*runtime.store, *runtime.composed, runtime.pictures, w);
                if (w.kind == Kind::list_box && !draw_list_rows(runtime, w))
                    return false;
                // Centre the leave prompt's ring without moving its caption or hit area.
                if (war_room && w.kind == Kind::check_box && w.name.text == "DontShow" &&
                    w.state >= 0 && static_cast<std::size_t>(w.state) < w.frames.size()) {
                    const auto& face = w.frames[static_cast<std::size_t>(w.state)];
                    const auto size = picture_size(*runtime.store, runtime.pictures, face);
                    w.y += (w.height - size.height) / 2;
                }
                if (w.kind == Kind::single_edit) {
                    const auto& entry = source.children[index];
                    const auto caret = runtime.opponents->caret_in(entry);
                    w.active = caret.has_value();
                    w.caret = static_cast<int32_t>(caret.value_or(0));
                    w.edit_text.text = runtime.opponents->shown_text(entry);
                    if (w.font.name.text.empty())
                        w.font.name.text = "lombardic (cd).gaf";
                } else if (w.kind == Kind::edit_box) {
                    if (war_room && w.name.text == "Biography")
                        continue;
                    // A War Room box of several lines starts at its top left.
                    w.kind = Kind::static_widget;
                    w.text_colour = {};
                    if (w.font.name.text.empty())
                        w.font.name.text = "lombardic (cd).gaf";
                    if (w.state >= 0 && w.state < formats::gui::limit::states) {
                        w.texts.resize(static_cast<std::size_t>(w.state) + 1);
                        set_hover_text(w.texts.back(), runtime.opponents->shown_text(w));
                        constexpr int32_t left = 1, top = 4, wrapped = 0x10;
                        if (war_room)
                            w.texts.back().alignment = left | top | wrapped;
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
            // The line typed in draws its own caret.
            for (std::size_t index = 0; index < source.children.size(); ++index) {
                auto& entry = source.children[index];
                if (entry.kind != Kind::edit_box)
                    continue;
                if (panel.children[index].kind == Kind::edit_box) {
                    if (!draw_biography(runtime, entry))
                        return false;
                    continue;
                }
                if (const auto caret = runtime.opponents->caret_in(entry))
                    draw_box_caret(
                        *runtime.store,
                        *runtime.composed,
                        runtime.pictures,
                        panel.children[index],
                        runtime.opponents->shown_text(entry),
                        *caret
                    );
            }
            if (&source == &panels.front())
                runtime.opponents->draw(*runtime.composed);
            runtime.opponents->draw_pictures(source, *runtime.composed);
        }
        const auto* hint = runtime.opponents->hint();
        return hint == nullptr || draw_hint(runtime, *hint);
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
    if (runtime.slider_held)
        for (const auto& part : runtime.slider_held->widgets)
            shown.children.at(static_cast<std::size_t>(&part - runtime.panel_root.children.data()))
                .state = part.state;
    // Each list in the room sets its own scroll bar's faces.
    std::array<formats::gui::Widget*, 2> lists{};
    if (!battle_dialog && runtime.room_open()) {
        lists.front() = ui::gui::panel::find(shown, "UserChat");
        if (runtime.people_shown)
            lists.back() = ui::gui::panel::find(shown, "PeopleList");
    }
    for (auto* list : lists) {
        if (!list)
            continue;
        const auto bar = static_cast<std::size_t>(list - shown.children.data()) + 1;
        for (std::size_t part = bar; part < bar + ui::gui::panel::ScrollBar::parts; ++part)
            shown.children.at(part).state = runtime.panel_root.children.at(part).state;
    }
    auto help = battle_dialog ? std::string{} : room_brain_help(runtime);
    if (help.empty())
        help = !battle_dialog && setup_visible(runtime)
                   ? runtime.menu->help_text()
                   : runtime.oa_screens->marks.help_text(runtime.menu->help_text());
    runtime.menu->apply_help(shown, help);
    runtime.composed = runtime.paused           ? runtime.paused->background
                       : runtime.lan_background ? *runtime.lan_background
                                                : *runtime.background_frame;
    if (battle_dialog && !runtime.paused->dimmed)
        dim_frame(*runtime.composed);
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
            // Faces with their own caption use the same font layout as a label. A coat of
            // arms has a font too, but only a picture, which stays in its place.
            const bool captioned =
                !child.font.name.text.empty() && child.name.text != "PlayerColor";
            if (captioned)
                place_caption(child);
            child.kind = captioned ? Kind::static_widget : Kind::window;
        }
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
    for (auto* list : lists)
        if (list && !draw_list_rows(runtime, *list))
            return false;
    // The room's own buttons are part of the picture a box dims.
    if (auto problem = draw_room_buttons(runtime, *runtime.composed); !problem.empty()) {
        fail(runtime, std::move(problem));
        return false;
    }
    if (runtime.room_open() && runtime.public_chat_hint) {
        constexpr int32_t lamp_x = 377, lamp_y = 366, width = 200;
        const auto* words = data::languages::pack_wording(
            "Toggle this button to include everyone in your gathering."
        );
        constexpr uint32_t rate = 30, last = multiplayer::HintOpening::full;
        const auto ticks =
            base::game_loop::scaled_clock(runtime.now - *runtime.public_chat_hint, rate);
        const multiplayer::HintOpening opening{static_cast<int32_t>(std::min(ticks, last))};
        if (!draw_hint(runtime, {words, lamp_x, lamp_y, width}, opening))
            return false;
    }
    if (runtime.options_dialog) {
        if (!draw_options(runtime, *runtime.composed))
            return false;
        if (!runtime.oa_screens->modal())
            return true;
    }
    if (!draw_chooser(runtime, *runtime.composed))
        return false;
    if (!battle_dialog && (setup_visible(runtime) || runtime.in_setup || runtime.in_multiplayer) &&
        !runtime.oa_screens->modal() && setup_buttons(runtime).empty())
        return true;
    if (runtime.playback_menu && runtime.dialog == Destination::pause &&
        !grey_diplomacy(runtime, shown))
        return false;
    if (!runtime.chooser && runtime.destination == menu::Destination::none)
        runtime.oa_screens->draw(*runtime.composed);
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

/// Whether a dialogue of the War Room, with nothing over it, hides the pointer.
bool pointer_hidden(const Runtime& runtime) {
    return runtime.opponents && !runtime.options_dialog && !runtime.oa_screens->modal() &&
           runtime.opponents->pointer_hidden();
}

/// Whether a finger has the battle, whose pointer is then drawn only under one on the field.
bool finger_hides_pointer(const Runtime& runtime) {
    return runtime.showing_battle && runtime.battle && runtime.touch_finger &&
           !battle_menu_open(*runtime.battle) && !battle_aims_open(*runtime.battle) &&
           !battle_question_open(*runtime.battle) &&
           oa::kingdoms::ui::touch::hides_pointer(runtime.touch);
}

} // namespace

namespace runtime_calls {

void release_menu_pictures(Runtime& runtime) {
    runtime.hover.release();
    runtime.pictures.release_pictures();
    runtime.oa_screens->release_pictures();
}

const Frame* cursor_picture(Runtime& runtime) {
    auto& cursor = runtime.cursor_over;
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

oa::present::CursorSet cursor_set(Runtime& runtime) {
    oa::present::CursorSet set;
    set.context = &runtime;
    set.frame = [](void* context, int32_t cursor, int32_t tick) -> oa::present::CursorPicture {
        auto& run = *static_cast<Runtime*>(context);
        const std::string_view sequence = cursor_name(*run.store, run.pictures, cursor);
        if (sequence.empty())
            return {};
        // The frame is a picture tree: it is drawn once, about the middle of
        // a picture larger than any cursor, and what it drew is kept.
        constexpr int32_t side = 128;
        constexpr int32_t centre = side / 2;
        const uint16_t clear = present::palette::transparent_sample;
        Frame drawn(side, side);
        std::fill_n(drawn.pixels(), drawn.stride() * side, clear);
        if (!draw_cursor(*run.store, drawn, centre, centre, run.pictures, sequence, tick).empty())
            return {};
        int32_t left = side, top = side, right = -1, bottom = -1;
        for (int32_t y = 0; y < side; ++y) {
            const uint16_t* row = drawn.pixels() + y * drawn.stride();
            for (int32_t x = 0; x < side; ++x) {
                if (row[x] == clear)
                    continue;
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
        if (right < left)
            return {};
        oa::present::CursorPicture picture;
        picture.width = right - left + 1;
        picture.height = bottom - top + 1;
        picture.hot_x = centre - left;
        picture.hot_y = centre - top;
        picture.key = clear;
        run.cursor_samples.clear();
        for (int32_t y = top; y <= bottom; ++y) {
            const uint16_t* row = drawn.pixels() + y * drawn.stride() + left;
            run.cursor_samples.insert(run.cursor_samples.end(), row, row + picture.width);
        }
        picture.samples = run.cursor_samples;
        return picture;
    };
    return set;
}

} // namespace runtime_calls

namespace {

/// With OA_KINGDOMS_POINTER_CURSOR set to 1, writes what the system says of
/// its pointer whenever that is not what the run wrote last.
void report_system_pointer(Runtime& runtime) {
    if (!runtime.pointer_report) {
        const auto flag = oa::platform::environment_value("OA_KINGDOMS_POINTER_CURSOR");
        runtime.pointer_report = flag && *flag == "1";
    }
    if (!*runtime.pointer_report)
        return;
    const SystemPointer pointer = runtime.window->system_pointer();
    std::string line = std::string("System pointer ") + (pointer.shown ? "shown" : "hidden") +
                       (pointer.game_cursor ? ", a game cursor" : ", the default cursor");
    if (line == runtime.pointer_reported)
        return;
    runtime.pointer_reported = line;
    runtime.pending.push_back(std::move(line));
}

} // namespace

namespace runtime_calls {

bool present_pointer_cursor(Runtime& runtime, std::string_view sequence, int32_t frame) {
    if (!runtime.window)
        return true;
    if (runtime.oa_screens->setup_goes_on()) {
        runtime.system_pointer = runtime.window->show_default_cursor();
        report_system_pointer(runtime);
        return !runtime.system_pointer;
    }
    const bool system = !pointer_hidden(runtime) && !finger_hides_pointer(runtime) &&
                        (runtime.options_dialog ? runtime.options_dialog->hardware_cursor()
                                                : runtime.hardware_cursor);
    if (!system) {
        if (runtime.system_pointer)
            runtime.window->show_cursor(0, nullptr);
        runtime.system_pointer = false;
        report_system_pointer(runtime);
        return true;
    }
    // One system cursor for each frame of each cursor: the window keeps it
    // under the cursor's number and frame, and is asked before the frame is
    // drawn again.
    constexpr uint64_t frames_to_a_cursor = 100000;
    const int32_t number = cursor_number(*runtime.store, runtime.pictures, sequence);
    const uint64_t identity = static_cast<uint64_t>(std::max(number, 0)) * frames_to_a_cursor +
                              static_cast<uint64_t>(std::max(frame, 0));
    oa::app::HardwareCursorPicture picture;
    if (number >= 0 && !runtime.window->holds_cursor(identity)) {
        const auto set = cursor_set(runtime);
        const auto drawn = set.frame(set.context, number, frame);
        // 1-5-5-5 samples become opaque 32-bit colours; the key's samples stay clear.
        runtime.cursor_colours.clear();
        for (const uint16_t sample : drawn.samples)
            runtime.cursor_colours.push_back(
                sample == drawn.key ? 0u : oa::present::output::rgb1555_display(sample)
            );
        picture = {drawn.width, drawn.height, drawn.hot_x, drawn.hot_y, runtime.cursor_colours};
    }
    runtime.system_pointer = number >= 0 && runtime.window->show_cursor(identity, &picture);
    if (!runtime.system_pointer)
        runtime.window->show_cursor(identity, nullptr);
    report_system_pointer(runtime);
    return !runtime.system_pointer;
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
    const bool hover_menu = !runtime.demo && !runtime.covered_menu &&
                            !runtime.oa_screens->modal() && !runtime.options_dialog &&
                            !runtime.story;
    // The campaign book does not return to the menu until it closes: its clips go.
    if (runtime.story)
        runtime.hover.release();
    else if (!hover_menu)
        runtime.hover.reset();
    else
        runtime.hover.draw(*runtime.frame, runtime.menu->hover_name(), movie_time(runtime));
    const auto sequence = runtime.match ? runtime.match->cursor() : cursor_sequence;
    if (!present_pointer_cursor(runtime, sequence, 0)) {
        runtime.changed = true;
        return true;
    }
    if (pointer_hidden(runtime) ||
        (runtime.story && runtime.story->journal.screen == Screen::loading))
        return true;
    // The window draws the cursor over its layer.
    if (runtime.oa_screens->cursor_over_layer())
        return cursor_picture(runtime) != nullptr;
    std::string problem = draw_cursor(
        *runtime.store,
        *runtime.frame,
        runtime.menu->pointer_x(),
        runtime.menu->pointer_y(),
        runtime.pictures,
        sequence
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
    lay_out_battle_touch(runtime);
    auto& frame = whole_battle(runtime);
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

/// Says which cursor the window draws over its layer, and where.
CursorOver cursor_over(const Runtime& runtime) {
    const bool playing = runtime.showing_battle;
    const auto& cursor = runtime.cursor_over;
    return {
        .cursor = !runtime.system_pointer && cursor ? &*cursor : nullptr,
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
    if (!runtime.showing_battle || !runtime.battle) {
        rest_stats(runtime.frame_stats);
        return true;
    }
    // Keep the local picture still under the question. A network battle
    // keeps stepping for the other players.
    if (!runtime.in_room && runtime.oa_screens->modal() &&
        runtime.oa_screens->screen_id() == OaScreens::close_question) {
        rest_stats(runtime.frame_stats);
        return cursor_picture(runtime) != nullptr;
    }
    begin_stats_frame(runtime.frame_stats, runtime.window.get());
    if ((runtime.touch_finger || runtime.touch_pad) && runtime.frame &&
        !battle_menu_open(*runtime.battle) && !battle_aims_open(*runtime.battle) &&
        !battle_question_open(*runtime.battle))
        step_battle_touch(runtime);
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
    ready_battle_input(runtime);
    const auto& marks = runtime.oa_screens->marks;
    hide_battle_menu(
        *runtime.battle,
        runtime.chooser || runtime.options_dialog,
        marks.in_battle() ? marks.help_text({}) : std::string{}
    );
    set_battle_frame_stats(*runtime.battle, runtime.frame_stats);
    runtime.photo->begin_frame();
    if (runtime.battle->state && runtime.battle->state->software) {
        auto& shown = *runtime.battle->state->software;
        const auto& chosen = runtime.oa_screens->settings();
        shown.smooth = chosen.smooth_motion;
        // The simulation ticks 30 times a second. That cap draws one picture
        // a tick, so the picture stays on the tick.
        shown.pace_units = chosen.max_frame_rate == 30;
    }
    const uint64_t step_began = oa::app::frame_pacing::steady_now_ns();
    aim_live_bench(runtime);
    auto problem = step_battle(
        *runtime.battle, result, *runtime.store, *runtime.frame, runtime.headless, runtime.pending
    );
    if (problem.empty() && runtime.oa_screens)
        runtime.oa_screens->aim_recording_camera();
    step_order_wheel(runtime);
    keep_battle_speed(runtime);
    runtime.under_cursor.clear();
    note_stats_draw(runtime.frame_stats, step_began);
    follow_recording(runtime);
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
    // The recording failed, not the game: the Library shows why.
    if (!problem.empty() && !runtime.watched_file.empty())
        return stop_watching(runtime, std::move(problem));
    // The question stands in front of the pages the battle menu opens.
    const bool asked = problem.empty() && !result && battle_question_open(*runtime.battle);
    if (asked) {
        runtime.options_dialog.reset();
        runtime.information = false;
    }
    if (problem.empty() && !result) {
        runtime.photo->end_frame();
        const bool photo = runtime.photo->open();
        const bool order_wheel = order_wheel_shown(runtime);
        if (!photo && runtime.battle && !battle_menu_open(*runtime.battle) &&
            !battle_aims_open(*runtime.battle) && !asked &&
            (runtime.touch_finger || runtime.touch_pad || order_wheel))
            paint_touch_overlay(runtime);
        if (runtime.chooser) {
            if (!draw_chooser(runtime, whole_battle(runtime))) {
                runtime.failed = true;
                return false;
            }
        } else if (runtime.options_dialog) {
            if (!draw_options(runtime, whole_battle(runtime))) {
                runtime.failed = true;
                return false;
            }
        } else if (
            photo || (battle_menu_open(*runtime.battle) && !asked) ||
            runtime.oa_screens->overlay_shown()
        ) {
            runtime.oa_screens->draw(whole_battle(runtime));
        }
        const bool over = runtime.oa_screens->cursor_over_layer();
        if (runtime.window) {
            // A dialog or a menu over the battle takes the resting cursor.
            const bool dialog = over || runtime.options_dialog;
            const auto sequence = dialog ? cursor_sequence : battle_cursor(*runtime.battle);
            const int32_t index = dialog ? 0 : battle_cursor_frame(*runtime.battle);
            report_battle_cursor(*runtime.battle, sequence, index, runtime.pending);
            // The system pointer takes the cursor on every one of these
            // frames, those with the window's layer included.
            const bool drawn = present_pointer_cursor(runtime, sequence, index);
            if (drawn && !over && !finger_hides_pointer(runtime)) {
                runtime.under_cursor.keep(*runtime.frame, runtime.battle_x, runtime.battle_y);
                problem = draw_cursor(
                    *runtime.store,
                    *runtime.frame,
                    runtime.battle_x,
                    runtime.battle_y,
                    runtime.pictures,
                    sequence,
                    index
                );
            }
        }
        // The window draws the cursor over its layer.
        if (over && cursor_picture(runtime) == nullptr) {
            runtime.failed = true;
            return false;
        }
    }
    if (!problem.empty()) {
        fail(runtime, std::move(problem));
        runtime.failed = true;
        return false;
    }
    if (!result)
        return true;
    // A network game goes on under its menu, and may end under Options or the
    // game information.
    runtime.options_dialog.reset();
    runtime.information = false;
    finish_battle(runtime);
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
        // The welcome covers the menu in a moment: until then the window keeps
        // what it shows, so that the menu does not flash.
        if (!last && tour_opens_soon(runtime))
            return;
        runtime.window->configure(window_display(runtime));
        std::optional<CursorOver> over;
        if (runtime.oa_screens->over_frame()) {
            over = cursor_over(runtime);
            // Off the keys overlay the battle's cursor is in the frame.
            if (!runtime.oa_screens->cursor_over_layer())
                over->cursor = nullptr;
        }
        const auto& shown = runtime.ground.shown;
        const uint64_t present_began = oa::app::frame_pacing::steady_now_ns();
        runtime.window->present(
            *runtime.frame,
            runtime.changed,
            last ? snapshot : nullptr,
            over ? &*over : nullptr,
            runtime.showing_battle && shown ? &*shown : nullptr
        );
        note_stats_present(runtime.frame_stats, present_began, runtime.window->present_wait_ns());
        note_live_bench(runtime);
        const auto& oa = *runtime.oa_screens;
        if (!main_buttons_visible(runtime) || runtime.options_dialog || oa.modal())
            runtime.window->read_menu({}, -1);
        else
            runtime.window->read_menu(oa.marks.buttons(), oa.marks.menu().focus);
        runtime.changed = false;
    }
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
