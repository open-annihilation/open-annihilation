// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/startup/library_demo_download.hpp"

#include "demo_registry.hpp"
#include "oa/app/shell/start_options.hpp"

namespace {
using Slot = oa::ui::library::GameSlot;

/// Exercises the two rows against a signed local catalogue in a temporary profile.
void demo_rows() {
    const Demo ta(demo_1997, nullptr);
    const Demo kingdoms(kingdoms_demo, nullptr, 2 * content::download_step_bytes);
    Registry site(ta, kingdoms);
    content::DemoSource source{
        site.options.builtin_folder, "ridge", now, {ta.release, kingdoms.release}
    };
    StartOptions options;
    options.headless_check = true;
    options.user_folder = site.player;
    options.data_dir = site.data;
    options.preferences_file = site.preferences;
    oa::ui::library::Games games;
    auto& first = games.rows[1];
    auto& second = games.rows[3];

    LibraryDemoDownload unattended(options);
    unattended.press(oa::ui::library::slot_of(oa::platform::GameId::totala, true));
    OA_CHECK(unattended.update(games));
    OA_CHECK(!first.installing && first.error == "Demo downloads are off.");
    prefs::Values values;
    content::turn_install_id_off(values, "ridge");
    prefs::save(site.preferences, values);
    LibraryDemoDownload worker(options, &source);
    worker.press(oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true));
    OA_CHECK(worker.update(games));
    OA_CHECK(!second.installing && second.error == "Demo downloads are off.");
    OA_CHECK(site.server.requests().empty());

    content::turn_install_id_on(values, "ridge");
    prefs::save(site.preferences, values);
    site.issue_slow(kingdoms);
    worker.press(oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true));
    worker.press(oa::ui::library::slot_of(oa::platform::GameId::totala, true));
    OA_CHECK(until([&] {
        worker.update(games);
        return second.installing && second.percent > 0 && second.percent < 100;
    }));
    OA_CHECK(!first.installing && second.error.empty());
    worker.press(oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true));
    OA_CHECK(until([&] {
        worker.update(games);
        return !second.installing;
    }));
    OA_CHECK(second.error.empty() && !second.installed);
    OA_CHECK(
        worker.installed(oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true)).empty()
    );
    OA_CHECK(!fs::exists(site.player / "Games" / "kingdoms-demo"));

    worker.press(oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true));
    OA_CHECK(until([&] {
        worker.update(games);
        return !second.installing;
    }));
    OA_CHECK(second.installed && second.error.empty());
    OA_CHECK(
        worker.installed(oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true)) ==
        site.player / "Games" / "kingdoms-demo"
    );
    OA_CHECK(
        archive_matches(site.player / "Games" / "kingdoms-demo" / "demo.hpi", kingdoms.release)
    );

    site.issue(ta);
    site.server.override_next(
        "/api/v1/downloads",
        json(
            428,
            R"({"error":"challenge_required","message":"confirm you are a person",)"
            R"("challenge":{"code":"HXQ7-4KP2","verify":"https://downloads.example.net/verify?c=HXQ7-4KP2",)"
            R"("expires":"2026-02-01T00:00:00Z","poll":3}})"
        )
    );
    worker.press(oa::ui::library::slot_of(oa::platform::GameId::totala, true));
    OA_CHECK(until([&] {
        worker.update(games);
        return !first.verification.empty() || !first.installing;
    }));
    OA_CHECK(first.verification == "downloads.example.net/verify · HXQ7-4KP2");
    OA_CHECK(first.status == "Enter this code on the verification page.");
    // The window of the check has the registry, the code and the whole page.
    OA_CHECK(first.check.has_value() && !second.check);
    OA_CHECK(
        (first.check ==
         oa::ui::library::GameCheck{
             "Ridge", "HXQ7-4KP2", "https://downloads.example.net/verify?c=HXQ7-4KP2", false
         })
    );
    worker.press(oa::ui::library::slot_of(oa::platform::GameId::totala, true));
    OA_CHECK(until([&] {
        worker.update(games);
        return !first.installing;
    }));
    OA_CHECK(first.verification.empty() && first.status.empty() && site.bodies(ta.path).empty());
    OA_CHECK(!first.check);

    // A check that ran out keeps its window, until another press asks again.
    site.server.override_next(
        "/api/v1/downloads",
        json(
            428,
            R"({"error":"challenge_required","message":"confirm you are a person",)"
            R"("challenge":{"code":"MNP3-8QR1","verify":"https://downloads.example.net/verify?c=MNP3-8QR1",)"
            R"("expires":"2026-02-01T00:00:00Z","poll":1}})"
        )
    );
    site.server.handle("GET", "/api/v1/challenges/MNP3-8QR1", [](const auto&) {
        return json(
            200, R"({"code":"MNP3-8QR1","state":"expired","expires":"2026-02-01T00:00:00Z"})"
        );
    });
    worker.press(oa::ui::library::slot_of(oa::platform::GameId::totala, true));
    OA_CHECK(until([&] {
        worker.update(games);
        return !first.installing;
    }));
    OA_CHECK(first.error == "Verification expired. Try again.");
    OA_CHECK(first.check && first.check->expired && first.check->code == "MNP3-8QR1");

    fixture::Reply damaged;
    damaged.body = ta.installer;
    damaged.body.back() ^= 1;
    site.server.override_next(ta.path, std::move(damaged), 2);
    worker.press(oa::ui::library::slot_of(oa::platform::GameId::totala, true));
    OA_CHECK(until([&] {
        worker.update(games);
        return !first.installing;
    }));
    OA_CHECK(first.error == "Demo file failed verification." && !first.installed);
    OA_CHECK(
        worker.installed(oa::ui::library::slot_of(oa::platform::GameId::totala, true)).empty()
    );
    OA_CHECK(!fs::exists(site.player / "Games" / "totala-demo"));
    worker.press(oa::ui::library::slot_of(oa::platform::GameId::totala, true));
    OA_CHECK(until([&] {
        worker.update(games);
        return !first.installing;
    }));
    OA_CHECK(first.installed && second.installed && first.error.empty());
    OA_CHECK(
        worker.installed(oa::ui::library::slot_of(oa::platform::GameId::totala, true)) ==
        site.player / "Games" / "totala-demo"
    );
    OA_CHECK(archive_matches(site.player / "Games" / "totala-demo" / "TADemo.hpi", ta.release));
    OA_CHECK(site.bodies(ta.path).size() == 3);
    OA_CHECK(site.bodies(kingdoms.path).size() == 2);
    OA_CHECK(!worker.update(games));
}

/// Presses Install on demos the registry does not offer, once and twice.
void demo_not_offered() {
    const Demo ta(demo_1997, nullptr);
    const Demo kingdoms(kingdoms_demo, nullptr);
    Registry site(ta, kingdoms);
    // The catalogue's installers are not the published ones.
    content::DemoSource source{
        site.options.builtin_folder, "ridge", now, {demo_1997, kingdoms_demo}
    };
    StartOptions options;
    options.headless_check = true;
    options.user_folder = site.player;
    options.data_dir = site.data;
    options.preferences_file = site.preferences;
    for (const auto slot :
         {oa::ui::library::slot_of(oa::platform::GameId::totala, true),
          oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true)}) {
        for (const int presses : {1, 2}) {
            LibraryDemoDownload worker(options, &source);
            oa::ui::library::Games games;
            auto& row = games.rows[static_cast<std::size_t>(slot)];
            for (int press = 0; press < presses; ++press)
                worker.press(slot);
            OA_CHECK(until([&] {
                worker.update(games);
                return !row.error.empty();
            }));
            OA_CHECK(row.error == "The demo is unavailable.");
            OA_CHECK(!row.installing && !row.installed);
        }
    }
    OA_CHECK(site.bodies("/api/v1/downloads").empty());
}

/// Takes Install back before the registry answers, then goes on with the same
/// row or the other.
void demo_withdrawn() {
    const Demo ta(demo_1997, nullptr);
    const Demo kingdoms(kingdoms_demo, nullptr);
    Registry site(ta, kingdoms);
    content::DemoSource source{
        site.options.builtin_folder, "ridge", now, {ta.release, kingdoms.release}
    };
    StartOptions options;
    options.headless_check = true;
    options.user_folder = site.player;
    options.data_dir = site.data;
    options.preferences_file = site.preferences;
    LibraryDemoDownload worker(options, &source);
    oa::ui::library::Games games;
    auto& first = games.rows[1];
    auto& second = games.rows[3];

    worker.press(oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true));
    worker.press(oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true));
    OA_CHECK(worker.update(games));
    OA_CHECK(!second.installing && second.error.empty());
    site.issue(ta);
    worker.press(oa::ui::library::slot_of(oa::platform::GameId::totala, true));
    worker.update(games);
    OA_CHECK(first.installing && !second.installing);
    OA_CHECK(until([&] {
        worker.update(games);
        return !first.installing;
    }));
    OA_CHECK(first.installed && first.error.empty() && !second.installed);

    site.issue(kingdoms);
    for (int press = 0; press < 3; ++press)
        worker.press(oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true));
    OA_CHECK(until([&] {
        worker.update(games);
        return !second.installing;
    }));
    OA_CHECK(second.installed && second.error.empty());
    OA_CHECK(site.bodies("/api/v1/downloads").size() == 2);
}
} // namespace

int main() {
    demo_rows();
    demo_not_offered();
    demo_withdrawn();
    return oa::test::check_exit_status();
}
