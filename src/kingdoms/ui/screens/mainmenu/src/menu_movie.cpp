// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_mainmenu/menu_movie.hpp"

#include "oa/kingdoms/media/video/software_clip.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/screens_mainmenu.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>

namespace oa::kingdoms::ui::screens_mainmenu {

namespace video = media::video;
namespace bink = formats::bink;

namespace {
constexpr int enter = 5;
constexpr int over = 6;
constexpr int leave = 7;

/// A movie is finished at the first tick beyond its last frame.
std::optional<uint32_t> frame_due(const bink::Movie& info, uint32_t elapsed) {
    constexpr uint64_t milliseconds_per_second = 1000;
    const auto frame =
        uint64_t(elapsed) * info.fps_numerator / (milliseconds_per_second * info.fps_denominator);
    if (frame >= info.frame_count)
        return std::nullopt;
    return static_cast<uint32_t>(frame);
}
} // namespace

/// One button owns its decoder and software surface for each available slot.
/// The clip services run synchronously on the menu thread.
struct MenuFigures::Figure {
    std::string name;
    video::MenuClipButton button{};
    std::array<video::MovieStorage, video::menu_clip_slots> storage{};
    std::array<video::SoftwareClip, video::menu_clip_slots> films{};
    video::SoftwareClips clips;
    video::ClipMovieHooks hooks{clips.hooks()};

    Figure(const AssetStore& files, const formats::gui::Widget& child, const char* prefix)
        : name(child.name.text),
          clips{files, storage, films, present::palette::pack_opaque, nullptr, true} {
        button.window.left = child.x;
        button.window.top = child.y;
        video::video_open_bink_slots(button, prefix, {&storage, &hooks});
    }

    // The clips and their services point into the figure.
    Figure(const Figure&) = delete;
    Figure& operator=(const Figure&) = delete;

    ~Figure() {
        for (size_t i = 0; i < storage.size(); ++i)
            video::video_close_bink_clip(button.clips[i], storage[i], hooks);
    }

    bool present(present::surface::Frame& frame, int slot, uint32_t elapsed) {
        auto& player = button.clips[slot];
        if (!player.bink)
            return false;
        const auto& clip = films[static_cast<size_t>(slot)];
        const auto due = frame_due(clip.reader.movie(), elapsed);
        if (!due)
            return false;
        auto& buffer = storage[static_cast<size_t>(slot)];
        buffer.movie.frame = *due + 1;
        clips.target = &frame;
        video::video_present_bink_frame(player, buffer, 1, hooks);
        clips.target = nullptr;
        if (!clip.picture.pixels.empty())
            return true;
        // A finished clip can play again. A damaged clip must stop asking
        // the menu to redraw a frame it cannot decode.
        video::video_close_bink_clip(player, buffer, hooks);
        return false;
    }
};

MenuFigures::MenuFigures() = default;
MenuFigures::~MenuFigures() = default;

void MenuFigures::open(const AssetStore& store, const formats::gui::Widget& root) {
    struct Named {
        const char* name;
        const char* prefix;
    };

    constexpr Named buttons[] = {
        {"PlayStory", "Movies\\gui\\girl"},
        {"PlayPlayer", "Movies\\gui\\knight"},
        {"PlayComputer", "Movies\\gui\\machine"},
        {"Credits", "Movies\\gui\\snort"},
    };
    release();
    store_ = &store;
    buttons_.clear();
    for (const auto& button : buttons) {
        const auto child =
            std::find_if(root.children.begin(), root.children.end(), [&](const auto& c) {
                return same_name(c.name.text, button.name);
            });
        if (child != root.children.end())
            buttons_.push_back({*child, button.prefix});
    }
    build();
}

void MenuFigures::build() {
    for (const auto& button : buttons_)
        figures_.push_back(std::make_unique<Figure>(*store_, button.control, button.prefix));
}

void MenuFigures::reset() noexcept {
    current_ = nullptr;
    held_ = false;
}

void MenuFigures::release() noexcept {
    reset();
    figures_.clear();
}

bool MenuFigures::active() const noexcept {
    return current_ && (slot_ == enter || current_->button.clips[slot_].bink);
}

void MenuFigures::draw(present::surface::Frame& target, std::string_view name, uint32_t now) {
    if (figures_.empty() && !buttons_.empty())
        build();
    Figure* hovered = nullptr;
    for (const auto& figure : figures_)
        if (same_name(figure->name, name))
            hovered = figure.get();
    if (hovered && (hovered != current_ || slot_ == leave)) {
        current_ = hovered;
        slot_ = enter;
        start_ = now;
        held_ = false;
        // The first move updates the help line before the figure appears.
        return;
    }
    if (!current_)
        return;
    // The pointer left before that frame. There is no departure to play.
    if (!hovered && !held_) {
        reset();
        return;
    }
    held_ = true;
    if (!hovered && slot_ != leave) {
        slot_ = leave;
        start_ = now;
    }
    if (current_->present(target, slot_, now - start_))
        return;
    if (slot_ == leave) {
        reset();
        return;
    }
    // When the pointer stays over the button its middle clip repeats.
    slot_ = over;
    start_ = now;
    current_->present(target, slot_, 0);
}

} // namespace oa::kingdoms::ui::screens_mainmenu
