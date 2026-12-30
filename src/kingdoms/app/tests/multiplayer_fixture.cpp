// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The menu font cache and the companion host used by the room tests.
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "lan.hpp"
#include "menu_controls.hpp"
#include "oa/test/check.hpp"
#include "oa/test/quiet_game_services.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <memory>
#include <set>
#include <sstream>
#include <thread>
#include <utility>
#include <vector>

namespace oa::kingdoms::app::fixture {

void bind_chat_font(ui::screens_multiplayer::Session& session, AssetStore& assets) {
    struct Menu {
        PictureCache cache;
        present::surface::Frame frame{640, 480};
    };

    session.chat_font = [menu = std::make_shared<Menu>(), &assets](const char* name) {
        auto& cache = menu->cache;
        const auto slot = cache.load_face(assets, menu->frame, name);
        OA_CHECK(slot >= 0);
        return ui::screens_multiplayer::ChatFont{cache.font_handler(), cache.font_store(), slot};
    };
}

void bind_measures(ui::screens_multiplayer::Session& session, AssetStore& assets) {
    const auto cache = std::make_shared<PictureCache>();
    session.text_width = [cache, &assets](const char* font, const std::string& text) {
        present::surface::Frame frame(1, 1);
        return cache->text_width(assets, frame, font, text);
    };
    session.text_height = [cache,
                           &assets](const char* font, const std::string& text, int32_t width) {
        present::surface::Frame frame(1, 1);
        return cache->text_height(assets, frame, font, text, width);
    };
    session.picture_frames = [cache, &assets](const ui::screens_multiplayer::DialogueIcon& icon) {
        formats::gui::Frame named;
        named.gaf.text = icon.file;
        named.sequence.text = icon.sequence;
        return picture_count(assets, *cache, named);
    };
}

struct CutWords::State {
    AssetStore& assets;
    PictureCache cache{};
    std::set<std::string> read{}; ///< labels already found whole

    /// Counts the samples a label's words fill.
    std::ptrdiff_t ink(formats::gui::Widget label, int32_t width, int32_t height) {
        label.frames.clear();
        label.children.clear();
        formats::gui::Widget root;
        root.children.push_back(std::move(label));
        present::surface::Frame frame(width, height);
        const auto drawn = draw_controls(assets, root, frame, cache);
        OA_CHECK(drawn.problem.empty());
        const auto* first = frame.pixels();
        const auto size = static_cast<std::ptrdiff_t>(frame.stride()) * frame.height();
        const auto clear = present::surface::Frame(1, 1).pixels()[0];
        return size - std::count(first, first + size, clear);
    }

    /// The samples a control fills on the screen.
    struct Box {
        int32_t left{640}, top{480}, right{}, bottom{};

        [[nodiscard]] bool meets(const Box& other) const {
            return left < other.right && other.left < right && top < other.bottom &&
                   other.top < bottom;
        }
    };

    /// Finds where a control's words, or its picture, stand.
    Box place(formats::gui::Widget control, bool words) {
        if (words)
            control.frames.clear();
        else
            control.texts.clear();
        control.children.clear();
        formats::gui::Widget root;
        root.children.push_back(std::move(control));
        Box box;
        present::surface::Frame frame(box.left, box.top);
        const auto clear = frame.pixels()[0];
        OA_CHECK(draw_controls(assets, root, frame, cache).problem.empty());
        const auto width = frame.width(), height = frame.height();
        for (int32_t y = 0; y < height; ++y)
            for (int32_t x = 0; x < width; ++x)
                if (frame.pixels()[y * frame.stride() + x] != clear) {
                    box.left = std::min(box.left, x);
                    box.top = std::min(box.top, y);
                    box.right = std::max(box.right, x + 1);
                    box.bottom = std::max(box.bottom, y + 1);
                }
        return box;
    }
};

CutWords::CutWords(AssetStore& assets) : state(std::make_shared<State>(assets)) {
}

std::string CutWords::find(const formats::gui::Widget& panel) {
    using formats::gui::Kind;
    constexpr int32_t wrapped = 0x10, left = 1;
    constexpr int32_t screen_width = 640, screen_height = 480;
    constexpr int32_t ample_width = 2400, ample_height = 1200;
    const auto words_of = [](const formats::gui::Widget& w) {
        const auto face = static_cast<std::size_t>(std::max(w.state, 0));
        return face < w.texts.size() ? w.texts[face].text.text : std::string{};
    };
    for (const auto& w : panel.children) {
        const auto words = words_of(w);
        if (words.empty() || w.enabled == 0 || w.width <= 0)
            continue;
        if (w.kind == Kind::check_box &&
            std::ranges::none_of(panel.children, [&](const auto& label) {
                return label.kind == Kind::static_widget && words_of(label) == words;
            }))
            return w.name.text + " has no label: " + words;
        if (w.kind != Kind::static_widget || w.font.name.text.empty())
            continue;
        auto& face = w.texts[static_cast<std::size_t>(std::max(w.state, 0))];
        std::string key = words + '|' + w.font.name.text;
        for (const int32_t part : {w.x, w.y, w.width, w.height, face.alignment})
            key += '|' + std::to_string(part);
        if (state->read.contains(key))
            continue;
        auto ample = w;
        // The label keeps its column: a letter can reach over its left edge, which the
        // screen's edge would cut.
        ample.y = 0;
        ample.height = ample_height;
        const bool wraps = (face.alignment & wrapped) != 0;
        if (!wraps) {
            ample.width = ample_width;
            ample.texts[static_cast<std::size_t>(std::max(w.state, 0))].alignment = left;
        }
        if (state->ink(w, screen_width, screen_height) !=
            state->ink(std::move(ample), ample_width, ample_height))
            return w.name.text + " is cut: " + words;
        state->read.insert(std::move(key));
    }
    return {};
}

std::string CutWords::find_cell(formats::gui::Widget room) {
    for (auto& w : room.children)
        if (!w.font.name.text.empty() && w.name.text != "PlayerColor" &&
            (w.kind == formats::gui::Kind::button || w.kind == formats::gui::Kind::stage_button))
            w.kind = formats::gui::Kind::static_widget;
    return find(room);
}

std::string CutWords::find_covered(const formats::gui::Widget& room) {
    using formats::gui::Kind;

    struct Standing {
        const formats::gui::Widget* control{};
        std::string words{};
        State::Box box{};
    };

    std::vector<Standing> shown;
    for (const auto& w : room.children) {
        if (w.enabled == 0 || w.width <= 0)
            continue;
        const auto face = static_cast<std::size_t>(std::max(w.state, 0));
        const bool lettered = !w.font.name.text.empty() && w.name.text != "PlayerColor";
        if (lettered && face < w.texts.size() && !w.texts[face].text.text.empty())
            shown.push_back({&w, w.texts[face].text.text, state->place(w, true)});
        else if (
            !lettered && w.kind != Kind::static_widget && w.kind != Kind::framed_window &&
            w.kind != Kind::group_box && face < w.frames.size()
        )
            shown.push_back({&w, {}, state->place(w, false)});
    }
    for (const auto& one : shown)
        for (const auto& other : shown)
            if (&one != &other && !one.words.empty() && one.box.meets(other.box))
                return one.control->name.text + " \"" + one.words + "\" stands over " +
                       other.control->name.text + ' ' + other.words;
    return {};
}

#if defined(__linux__)
void with_host(const std::string& address, const std::function<void()>& visit) {
    std::ostringstream progress;
    const oa::test::QuietGameServices quiet;
    LanRoom host(true, progress, quiet);
    OA_CHECK(host.addresses(address, address));
    const auto problem = host.connect();
    OA_CHECK(problem.empty());
    if (!problem.empty())
        return;
    std::string failure;
    std::atomic<bool> done{};
    std::thread peer([&] {
        while (!done && host.stage() == LanStage::waiting) {
            failure = host.poll(true);
            if (!failure.empty())
                break;
        }
    });
    visit();
    done = true;
    peer.join();
    OA_CHECK(failure.empty());
    OA_CHECK(host.stage() == LanStage::opening);
}
#endif

} // namespace oa::kingdoms::app::fixture
