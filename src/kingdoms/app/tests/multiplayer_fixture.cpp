// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The menu font cache and the companion host used by the room tests.
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "lan.hpp"
#include "menu_controls.hpp"
#include "oa/test/check.hpp"

#include <atomic>
#include <memory>
#include <sstream>
#include <thread>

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
    session.picture_frames = [cache, &assets](const ui::screens_multiplayer::DialogueIcon& icon) {
        formats::gui::Frame named;
        named.gaf.text = icon.file;
        named.sequence.text = icon.sequence;
        return picture_count(assets, *cache, named);
    };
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
