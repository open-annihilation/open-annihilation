// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The menu font cache and the companion host used by the room tests.
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "lan.hpp"
#include "menu_controls.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <memory>
#include <set>
#include <sstream>
#include <thread>
#include <utility>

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
        ample.x = ample.y = 0;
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

#if defined(__linux__)
void with_host(const std::string& address, const std::function<void()>& visit) {
    std::ostringstream progress;
    LanRoom host(true, progress);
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
