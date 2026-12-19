// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_mainmenu/menu_movie.hpp"

#include "oa/kingdoms/media/video/player.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/screens_mainmenu.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <utility>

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

/// Copies a row of blue, green, red and padding bytes to an opaque menu picture.
void copy_row(const uint8_t* source, std::span<uint16_t> row) {
    for (auto& pixel : row) {
        pixel = present::palette::pack_opaque(source[2], source[1], source[0]);
        source += 4;
    }
}
} // namespace

/// One button owns its decoder and software surface for each available slot.
/// The clip services run synchronously on the menu thread.
struct MenuFigures::Figure {
    struct Decoder {
        std::vector<uint8_t> bytes;
        bink::Reader reader{};
        bink::Frame picture{};
    };

    const AssetStore& store;
    std::string name;
    video::MenuClipButton button{};
    std::array<video::MovieStorage, video::menu_clip_slots> storage{};
    std::array<std::unique_ptr<Decoder>, video::menu_clip_slots> decoders{};
    std::array<std::span<const uint16_t>, video::menu_clip_slots> surfaces{};
    present::surface::Frame* target{};
    video::ClipMovieHooks hooks{};

    static Figure& get(void* context) { return *static_cast<Figure*>(context); }

    /// During an open, the movie record, decoder, pixels and surface are
    /// addressed by the same button slot. Slots four through seven are nonzero.
    oa_ref32 open_clip(const char* path, video::MovieInfo& info) {
        auto file = store.read_if_present(path, LoosePolicy::prefer_loose);
        if (!file)
            return 0;
        auto clip = std::make_unique<Decoder>();
        clip->bytes = std::move(file->bytes);
        if (bink::Reader::open(clip->bytes, clip->reader) != bink::Error::none)
            return 0;
        const auto& movie = clip->reader.movie();
        if (!movie.fps_denominator || !movie.fps_numerator)
            return 0;
        info.width = movie.width;
        info.height = movie.height;
        info.count = movie.frame_count;
        for (oa_ref32 id = 0; id < storage.size(); ++id) {
            if (&storage[id].movie == &info) {
                storage[id].pixel_slot = id;
                decoders[id] = std::move(clip);
                return id;
            }
        }
        return 0;
    }

    /// The menu uses the whole picture surface at its native size.
    void blit(int32_t id, const video::MovieQuad& corners) {
        const auto index = static_cast<size_t>(id);
        if (decoders[index]->picture.pixels.empty())
            return;
        const auto& movie = storage[index].movie;
        const auto left = static_cast<int64_t>(corners[0].x);
        const auto top = static_cast<int64_t>(corners[0].y);
        const auto first = std::max<int64_t>(0, left);
        const auto limit = std::min<int64_t>(target->width(), left + movie.width);
        if (first >= limit)
            return;
        const auto bottom = std::min<int64_t>(target->height(), top + movie.height);
        for (auto y = std::max<int64_t>(0, top); y < bottom; ++y) {
            const auto offset = static_cast<size_t>((y - top) * movie.width + first - left);
            auto* row = target->pixels() + static_cast<size_t>(y * target->stride() + first);
            std::copy_n(surfaces[index].data() + offset, static_cast<size_t>(limit - first), row);
        }
    }

    Figure(const AssetStore& files, const formats::gui::Widget& child, const char* prefix)
        : store(files), name(child.name.text) {
        button.window.left = child.x;
        button.window.top = child.y;
        hooks.context = this;
        hooks.open = [](void* p, const char* path, uint32_t, video::MovieInfo& info) {
            return get(p).open_clip(path, info);
        };
        hooks.close = [](void* p, oa_ref32 id) { get(p).decoders[id].reset(); };
        // The frame clock has already selected a due picture.
        hooks.wait = [](void*, oa_ref32) -> int32_t { return 0; };
        hooks.decode = [](void* p, oa_ref32 id, video::MovieInfo& info) {
            auto& clip = *get(p).decoders[id];
            if (clip.reader.decode(info.frame - 1, clip.picture) != bink::Error::none)
                clip.picture.pixels.clear();
        };
        hooks.next = [](void*, oa_ref32, video::MovieInfo& info) { ++info.frame; };
        hooks.copy = [](void* p,
                        oa_ref32 id,
                        std::span<uint16_t> pixels,
                        uint32_t,
                        uint32_t,
                        uint32_t,
                        uint32_t,
                        uint32_t) {
            const auto& picture = get(p).decoders[id]->picture;
            if (!picture.pixels.empty())
                copy_row(picture.pixels.data(), pixels);
        };
        // CPU pixels are immediately visible, with no display lock or upload.
        hooks.begin = [](void*) {};
        hooks.end = hooks.begin;
        hooks.state = [](void*, uint32_t) {};
        hooks.query = [](void*, uint32_t selector) -> uint32_t {
            if (selector == 7)
                return bink::Limits{}.max_width;
            if (selector == 8)
                return bink::Limits{}.max_height;
            return 0;
        };
        hooks.create =
            [](
                void* p, uint32_t, uint32_t, uint32_t, std::span<const uint16_t> pixels, uint32_t
            ) -> int32_t {
            auto& figure = get(p);
            for (size_t id = 0; id < figure.storage.size(); ++id) {
                if (figure.storage[id].pixels.data() == pixels.data()) {
                    figure.surfaces[id] = pixels;
                    return static_cast<int32_t>(id);
                }
            }
            return 0;
        };
        hooks.upload = [](void*, int32_t) {};
        hooks.draw = [](void* p, int32_t id, const video::MovieQuad& corners) {
            get(p).blit(id, corners);
        };
        hooks.release = [](void* p, int32_t id) { get(p).surfaces[static_cast<size_t>(id)] = {}; };
        video::video_open_bink_slots(button, prefix, {&storage, &hooks});
    }

    ~Figure() {
        for (size_t i = 0; i < storage.size(); ++i)
            video::video_close_bink_clip(button.clips[i], storage[i], hooks);
    }

    bool present(present::surface::Frame& frame, int slot, uint32_t elapsed) {
        auto& player = button.clips[slot];
        if (!player.bink)
            return false;
        const auto& clip = *decoders[player.bink];
        const auto due = frame_due(clip.reader.movie(), elapsed);
        if (!due)
            return false;
        auto& buffer = storage[static_cast<size_t>(slot)];
        buffer.movie.frame = *due + 1;
        target = &frame;
        video::video_present_bink_frame(player, buffer, 1, hooks);
        target = nullptr;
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
