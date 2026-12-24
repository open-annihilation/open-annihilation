// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "library_demo_download.hpp"

#include "demo_registry.hpp"
#include "oa/app/app.hpp"

namespace {
using Slot = oa::ui::library::GameSlot;

/// Exercises the two rows against a signed local catalogue in a temporary profile.
void demo_rows() {
    const Demo ta(demo_1997, nullptr);
    const Demo kingdoms(kingdoms_demo, nullptr, 2 * content::download_step_bytes);
    Registry site(ta, kingdoms);
    content::DemoSource source{
        site.options.builtin_folder, "ridge", now, ta.release, kingdoms.release
    };
    Options options;
    options.headless_check = true;
    options.user_folder = site.player;
    options.data_dir = site.data;
    options.preferences_file = site.preferences;
    oa::ui::library::Games games;
    auto& first = games.rows[1];
    auto& second = games.rows[3];

    LibraryDemoDownload unattended(options);
    unattended.press(Slot::totala_demo);
    OA_CHECK(unattended.update(games));
    OA_CHECK(!first.installing && first.error == "Demo downloads are off.");
    prefs::Values values;
    content::turn_install_id_off(values, "ridge");
    prefs::save(site.preferences, values);
    LibraryDemoDownload worker(options, &source);
    worker.press(Slot::kingdoms_demo);
    OA_CHECK(worker.update(games));
    OA_CHECK(!second.installing && second.error == "Demo downloads are off.");
    OA_CHECK(site.server.requests().empty());

    content::turn_install_id_on(values, "ridge");
    prefs::save(site.preferences, values);
    site.issue_slow(kingdoms);
    worker.press(Slot::kingdoms_demo);
    worker.press(Slot::totala_demo);
    OA_CHECK(until([&] {
        worker.update(games);
        return second.installing && second.percent > 0 && second.percent < 100;
    }));
    OA_CHECK(!first.installing && second.error.empty());
    worker.press(Slot::kingdoms_demo);
    OA_CHECK(until([&] {
        worker.update(games);
        return !second.installing;
    }));
    OA_CHECK(second.error.empty() && !second.installed);
    OA_CHECK(worker.installed(Slot::kingdoms_demo).empty());
    OA_CHECK(!fs::exists(site.player / "Games" / "kingdoms-demo"));

    worker.press(Slot::kingdoms_demo);
    OA_CHECK(until([&] {
        worker.update(games);
        return !second.installing;
    }));
    OA_CHECK(second.installed && second.error.empty());
    OA_CHECK(worker.installed(Slot::kingdoms_demo) == site.player / "Games" / "kingdoms-demo");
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
    worker.press(Slot::totala_demo);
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
    worker.press(Slot::totala_demo);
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
    worker.press(Slot::totala_demo);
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
    worker.press(Slot::totala_demo);
    OA_CHECK(until([&] {
        worker.update(games);
        return !first.installing;
    }));
    OA_CHECK(first.error == "Demo file failed verification." && !first.installed);
    OA_CHECK(worker.installed(Slot::totala_demo).empty());
    OA_CHECK(!fs::exists(site.player / "Games" / "totala-demo"));
    worker.press(Slot::totala_demo);
    OA_CHECK(until([&] {
        worker.update(games);
        return !first.installing;
    }));
    OA_CHECK(first.installed && second.installed && first.error.empty());
    OA_CHECK(worker.installed(Slot::totala_demo) == site.player / "Games" / "totala-demo");
    OA_CHECK(archive_matches(site.player / "Games" / "totala-demo" / "TADemo.hpi", ta.release));
    OA_CHECK(site.bodies(ta.path).size() == 3);
    OA_CHECK(site.bodies(kingdoms.path).size() == 2);
    OA_CHECK(!worker.update(games));
}
} // namespace

int main() {
    demo_rows();
    return oa::test::check_exit_status();
}
