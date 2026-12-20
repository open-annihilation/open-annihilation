// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "recordings.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/trash.hpp"
#include "oa/ui/kit/layout.hpp"

#include <algorithm>

namespace oa::kingdoms::ui::screens_multiplayer {
namespace {
using namespace oa::ui::kit;
namespace fs = std::filesystem;
constexpr Rect list_box{92, 112, 210, 200};
constexpr int row_height = 28;
constexpr int visible = list_box.height / row_height;

/// One complete row in the visible part of the list.
constexpr Rect row_bounds(int slot) {
    return {list_box.x, list_box.y + slot * row_height, list_box.width, row_height};
}

struct Button {
    const char* name{};
    const char* label{};
    Rect rect{};
    ButtonStyle style{};
    const char* help{};
    const char* sound{};
};

constexpr Button buttons[] = {
    {"DeleteGame",
     "Delete",
     {250, 374, 88, 24},
     ButtonStyle::danger,
     "Delete selected recording",
     "reset.wav"},
    {"Watch",
     "Watch",
     {460, 374, 84, 24},
     ButtonStyle::accent,
     "Watch the selected recording",
     "ok.wav"},
    {"Cancel", "Cancel", {92, 374, 88, 24}, ButtonStyle::quiet, "Cancel", "cancel.wav"}
};
constexpr Button answers[] = {
    {"No", "No", {252, 286, 120, 28}, ButtonStyle::filled, "No", "cancel.wav"},
    {"Yes", "Yes", {384, 286, 120, 28}, ButtonStyle::danger, "Yes", "ok.wav"}
};

constexpr Button accept{"Ok", "OK", {252, 286, 120, 28}, ButtonStyle::accent, "OK", "ok.wav"};

/// Keeps long names and folder paths inside their own column.
void line(const Canvas& c, Rect box, std::string_view text, Colour ink) {
    box_text(clipped(c, box), FontRole::regular, text, box, Align::left, ink);
}

/// Draws the file list, the selected game's details and the delete question.
void dialog(const Canvas& c, const Recordings& rows, const fs::path& folder) {
    constexpr Rect bounds{80, 78, 480, 324};
    fill_corner_rect(c, bounds, 10, colour::panel);
    outline_corner_rect(c, bounds, 10, colour::accent);
    line(c, {92, 80, 210, 30}, "Recordings", colour::text);
    line(c, {312, 80, 232, 30}, "Newest first", colour::text_secondary);
    fill_rect(c, list_box, colour::list);
    fill_corner_rect(c, {312, 112, 232, 200}, 6, colour::list);
    const bool empty = rows.files.empty();
    if (empty) {
        line(c, {100, 118, 195, 24}, "No recordings yet", colour::text);
        line(c, {92, 320, 452, 24}, oa::platform::path_to_utf8(folder), colour::text_secondary);
    } else {
        for (int i = rows.first;
             i < rows.first + visible && i < static_cast<int>(rows.files.size());
             ++i) {
            const auto row = row_bounds(i - rows.first);
            if (rows.selected == i)
                fill_rect(c, row, colour::list_selected);
            line(
                c, {row.x + 8, row.y, row.width - 15, row.height}, rows.files[i].title, colour::text
            );
        }
        const auto& game = rows.files[rows.selected];
        fill_corner_rect(c, {324, 124, 140, 90}, 4, colour::panel);
        const oa::ui::frontend_renderer::RgbaPicture map{game.width, game.height, game.thumbnail};
        if (oa::ui::frontend_renderer::picture_drawable(map))
            draw_picture(c, {324, 124, 140, 90}, map);
        line(c, {324, 222, 208, 16}, "Players  " + game.players, colour::text_secondary);
        line(c, {324, 240, 208, 16}, "Map  " + game.map, colour::text);
        line(c, {324, 258, 208, 16}, "Length  " + game.length, colour::text_secondary);
    }
    line(c, {92, 344, 452, 24}, rows.message.empty() ? rows.help : rows.message, colour::text);
    for (const auto& b : buttons) {
        ButtonLook look;
        look.caption = b.label;
        look.style = b.style;
        look.hovered = rows.hover == b.name;
        look.held = rows.held == b.name;
        look.enabled = !empty || b.style == ButtonStyle::quiet;
        draw_button(c, b.rect, look);
    }
    if (!rows.asking && !rows.refused)
        return;
    constexpr Rect question{120, 130, 400, 200};
    fill_corner_rect(c, question, 10, colour::panel);
    outline_corner_rect(c, question, 10, colour::accent);
    if (rows.refused) {
        line(c, {136, 142, 368, 22}, "Cannot play recording", colour::text);
        line(c, {136, 174, 368, 72}, rows.message, colour::text);
        draw_button(
            c,
            accept.rect,
            {accept.label, accept.style, rows.hover == accept.name, rows.held == accept.name}
        );
        return;
    }
    line(c, {136, 142, 368, 22}, "Delete recording?", colour::text);
    line(c, {136, 174, 368, 26}, rows.files[rows.selected].title, colour::text);
    line(
        c,
        {136, 206, 368, 26},
        oa::platform::system_has_trash() ? "Move this recording to the trash?"
                                         : "Delete this recording permanently?",
        colour::text_secondary
    );
    for (const auto& b : answers)
        draw_button(c, b.rect, {b.label, b.style, rows.hover == b.name, rows.held == b.name});
}
} // namespace

formats::gui::Widget recording_panel() {
    formats::gui::Widget panel;
    auto add = [&](const char* name, Rect box, formats::gui::Kind kind) {
        auto& w = panel.children.emplace_back();
        w.name.text = name;
        w.name.length = static_cast<int32_t>(w.name.text.size());
        w.kind = kind;
        w.x = box.x;
        w.y = box.y;
        w.width = box.width;
        w.height = box.height;
    };
    add("GameList", list_box, formats::gui::Kind::list_box);
    for (const auto& b : buttons) {
        add(b.name, b.rect, formats::gui::Kind::button);
        auto& w = panel.children.back();
        w.state_count = 3;
        w.state = 2;
        w.help.text.text = b.help;
        w.help.text.length = static_cast<int32_t>(w.help.text.text.size());
        w.sounds.resize(1);
        w.sounds[0].name.text = b.sound;
        w.sounds[0].name.length = static_cast<int32_t>(w.sounds[0].name.text.size());
    }
    return panel;
}

std::string_view Recordings::answer(int x, int y) const {
    if (refused)
        return contains(accept.rect, {x, y}) ? accept.name : "";
    for (const auto& button : answers)
        if (contains(button.rect, {x, y}))
            return button.name;
    return {};
}

void Recordings::sound(const Session& session, std::string_view name) const {
    if (!session.sound || name.empty())
        return;
    if (name == accept.name)
        session.sound(session.context, accept.sound);
    for (const auto& button : answers)
        if (name == button.name)
            session.sound(session.context, button.sound);
}

std::optional<int> Recordings::row_at(int x, int y) const {
    for (int slot = 0; slot < visible && first + slot < static_cast<int>(files.size()); ++slot)
        if (contains(row_bounds(slot), {x, y}))
            return first + slot;
    return {};
}

void Recordings::select(int row) {
    last_click.reset();
    selected = std::clamp(row, 0, std::max(0, static_cast<int>(files.size()) - 1));
    first = std::clamp(first, std::max(0, selected - visible + 1), selected);
    message.clear();
}

void Recordings::read(const Session& session) {
    files.clear();
    pictured.clear();
    refused = false;
    hover.clear();
    held.clear();
    help.clear();
    held_row.reset();
    asking = false;
    first = 0;
    std::error_code error;
    if (!session.folder.empty()) {
        for (fs::directory_iterator it(session.folder, error), end; !error && it != end;
             it.increment(error)) {
            std::error_code fault;
            const auto& path = it->path();
            const bool relay = path.extension() == ".cgr1";
            if ((!relay && path.extension() != ".tkd") ||
                !fs::is_regular_file(it->symlink_status(fault)))
                continue;
            // Watching a relay log leaves a recording of its game beside it.
            if (relay && fs::is_regular_file(fs::path(path).replace_extension(".tkd"), fault))
                continue;
            Recording item;
            item.file = path;
            const auto modified = it->last_write_time(fault);
            item.modified = modified;
            if (fault)
                continue;
            item.relay = relay;
            item.title = (relay ? "Core Prime: " : "") + oa::platform::path_to_utf8(path.stem());
            if (session.describe)
                session.describe(item);
            if (item.file != path || item.modified != modified)
                continue;
            files.push_back(std::move(item));
        }
    }
    std::sort(files.begin(), files.end(), [](const Recording& a, const Recording& b) {
        if (a.relay != b.relay)
            return !a.relay;
        if (a.modified != b.modified)
            return a.modified > b.modified;
        return a.file < b.file;
    });
    select(0);
    if (error && error != std::errc::no_such_file_or_directory)
        message = error.message();
}

Action Recordings::press(std::string_view name, bool twice, std::string& value) {
    if (refused) {
        if (name == "Ok" || name == "Cancel") {
            refused = false;
            message.clear();
        }
        return Action::none;
    }
    if (asking) {
        if (name == "Yes") {
            const auto& file = files[selected];
            std::error_code error;
            if (!fs::is_regular_file(fs::symlink_status(file.file, error)) ||
                fs::last_write_time(file.file, error) != file.modified || error) {
                message = "Recording changed. Reopen Recordings.";
            } else {
                const auto moved = oa::platform::move_to_trash(file.file);
                if (moved.moved) {
                    files.erase(files.begin() + selected);
                    select(selected);
                } else
                    message = moved.error;
            }
        }
        if (name == "No" || name == "Yes" || name == "Cancel")
            asking = false;
        return Action::none;
    }
    if (name == "Cancel")
        return Action::dismiss;
    if (files.empty())
        return Action::none;
    if (name == "DeleteGame")
        asking = true;
    if (name == "Watch" || (name == "GameList" && twice)) {
        const auto& file = files[selected];
        message = file.refusal;
        refused = !message.empty();
        if (message.empty()) {
            value = oa::platform::path_to_utf8(file.file);
            return Action::watch;
        }
    }
    return Action::none;
}

void Recordings::draw(present::surface::Frame& frame, bool list, const Session& session) {
    if (list && session.picture && !files.empty() && pictured != files[selected].file) {
        pictured = files[selected].file;
        session.picture(session.context, files[selected]);
    }
    const ToneSetGuard tone(ToneSet::kingdoms);
    if (!fonts)
        fonts = oa::platform::text_font::FontStack::open(
            oa::platform::text_font::bundled_font_directory()
        );
    auto pixels = oa::ui::paint::make_canvas(frame.width(), frame.height());
    oa::ui::paint::Painter painter(pixels);
    Fonts faces;
    faces.modern = fonts.get();
    faces.size_class = size_class_of(frame.width(), frame.height());
    Canvas c;
    c.fonts = &faces;
    c.smooth.painter = &painter;
    c.smooth.fonts = fonts.get();
    const bool down = held == "Recordings";
    const bool over = hover == "Recordings";
    const Colour gold = down   ? Colour{150, 112, 40}
                        : over ? Colour{255, 223, 115}
                               : Colour{214, 172, 66};
    constexpr Colour shadow{49, 30, 15}, paper{241, 212, 152}, ink{73, 43, 14};
    fill_corner_rect(c, {515, 33, 54, 54}, 27, shadow);
    fill_corner_rect(c, {516, 34, 52, 52}, 26, gold);
    fill_corner_rect(c, {518, 36, 48, 48}, 24, {122, 72, 26});
    outline_corner_rect(c, {519, 37, 46, 46}, 23, paper);
    fill_corner_rect(c, {521, 39, 42, 42}, 21, shadow);
    fill_rect(c, {531, 48, 22, 24}, paper);
    for (int y : {45, 69}) {
        fill_corner_rect(c, {528, y, 28, 6}, 3, gold);
        outline_corner_rect(c, {528, y, 28, 6}, 3, ink);
        fill_rect(c, {531, y + 1, 22, 1}, paper);
    }
    for (int x = -10; x <= 10; ++x) {
        const int half = 6 - (x * x + 10) / 20;
        fill_rect(c, {542 + x, 60 - half, 1, half * 2 + 1}, ink);
    }
    fill_corner_rect(c, {537, 55, 10, 10}, 5, gold);
    fill_corner_rect(c, {539, 57, 6, 6}, 3, shadow);
    fill_rect(c, {542, 57, 2, 2}, paper);
    if (list)
        dialog(c, *this, session.folder);
    std::size_t offset = 0;
    for (int y = 0; y < frame.height(); ++y)
        for (int x = 0; x < frame.width(); ++x, offset += 4)
            if (pixels.rgba[offset + 3])
                frame.pixels()[y * frame.stride() + x] = present::palette::pack_opaque(
                    pixels.rgba[offset], pixels.rgba[offset + 1], pixels.rgba[offset + 2]
                );
}
} // namespace oa::kingdoms::ui::screens_multiplayer
