// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Both Game files offers against a signed local registry. Two optional
// arguments name the published installers, in game order.
#include "demo_registry.hpp"

namespace {
// A signed catalogue the player adds may describe installers, but it
// cannot take the built-in registry's place on Game files.
void added_registry(Registry& fixture, DemoRelease release) {
    auto options = fixture.options;
    options.player_folder = fixture.root / "other-player";
    options.data_folder = fixture.root / "other-data";
    options.builtin_folder.clear();
    options.game_id = "totala-demo";
    content::Service service(options);
    service.start();
    const auto request =
        service.check_registry_file(read_bytes(fixture.options.builtin_folder / "ridge.yaml"));
    std::optional<content::RegistryCheck> check;
    OA_CHECK(until([&] {
        check = service.registry_check(request);
        return check.has_value();
    }));
    if (!check)
        return;
    OA_CHECK(check->refusal == registry::Refusal::none);
    OA_CHECK(check->packages == 2 && check->kinds.size() == 1);
    if (!check->kinds.empty()) {
        OA_CHECK(check->kinds.front().first == oa::data::catalogue::Kind::installer);
        OA_CHECK(check->kinds.front().second == 2);
    }
    OA_CHECK(service.add_checked_registry(request, nullptr) == registry::Refusal::none);
    OA_CHECK(service.snapshot()->entries.size() == 1);
    content::DemoDownload task(
        service, fixture.downloads, options.player_folder, fixture.preferences, release, "ridge"
    );
    OA_CHECK(task.poll() && !task.offered());
}

// The last cancel that can stop an install precedes the archive check.
// Hold the worker at that boundary so the press cannot race the rename.
void cancel_during_unpack(Registry& fixture, const content::Snapshot& snapshot, const Demo& demo) {
    auto target = content::download_target(snapshot, "ridge", demo.release.folder_name, nullptr);
    OA_CHECK(target.has_value());
    if (!target)
        return;
    std::atomic<bool> finish{false};
    auto options = fixture.downloads;
    options.persistent = false;
    options.handoff_context = &finish;
    options.handoff = [](void* context, uint64_t, const fs::path&, const content::InstallOrigin&) {
        return until([&] { return static_cast<std::atomic<bool>*>(context)->load(); });
    };
    content::Downloads queue(options);
    queue.start(snapshot);
    queue.set_install_id(
        "ridge", content::read_install_id(prefs::load(fixture.preferences), "ridge").text
    );
    const auto id = queue.queue(*target, content::DownloadReason::install, nullptr);
    OA_CHECK(id.has_value());
    if (!id)
        return;
    OA_CHECK(until([&] {
        return queue.view().front().state == content::DownloadState::handing_over;
    }));
    queue.cancel(*id);
    OA_CHECK(queue.view().front().state == content::DownloadState::handing_over);
    finish.store(true);
    OA_CHECK(until([&] {
        return queue.view().front().state != content::DownloadState::handing_over;
    }));
    OA_CHECK(queue.view().front().state == content::DownloadState::done);

    // A regular package still needs the Library to finish its install.
    content::DownloadTarget mod;
    mod.registry = "ridge";
    mod.key = "ordinary";
    mod.release = 1;
    mod.size = 3;
    const std::string hash = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    mod.sha256 = sha::parse_hex(hash).value();
    const auto file = content::downloads_folder(options.data_folder) / (hash + ".oamod");
    std::ofstream(file) << "abc";
    const auto ordinary = queue.queue(mod, content::DownloadReason::install, nullptr);
    OA_CHECK(ordinary.has_value());
    if (ordinary) {
        OA_CHECK(until([&] {
            const auto state = queue.view().back().state;
            return state == content::DownloadState::installing ||
                   state == content::DownloadState::done;
        }));
        OA_CHECK(queue.view().back().state == content::DownloadState::installing);
        queue.cancel(*ordinary);
        OA_CHECK(queue.view().back().state == content::DownloadState::cancelled);
    }
    OA_CHECK(fs::remove(file));

    // A short ordinary package fails on the first answer. Only an installer
    // gets another fetch automatically when the length disagrees.
    const std::string path = "/v1/p/" + hash + ".oamod";
    fixture.server.serve_bytes(path, {'a', 'b'});
    mod.files.push_back(oa::formats::url::parse_http_url(fixture.server.url(path)).value());
    const auto short_mod = queue.queue(mod, content::DownloadReason::install, nullptr);
    OA_CHECK(short_mod.has_value());
    if (!short_mod)
        return;
    OA_CHECK(until([&] { return queue.view().back().state == content::DownloadState::failed; }));
    OA_CHECK(queue.view().back().failure == content::DownloadFailure::server_file_differs);
    OA_CHECK(fixture.bodies(path).size() == 1);
    OA_CHECK(!fs::exists(file));

    // Resume a larger package. The range ends one byte short. Cancel
    // after the next whole step and before the last byte of that range.
    mod.size = 2097154;
    mod.sha256 = sha::digest_of(Bytes(2097154));
    const auto digest = sha::to_hex(mod.sha256);
    const std::string stem = std::string(digest.begin(), digest.end()) + ".oamod";
    const auto part = content::downloads_folder(options.data_folder) / (stem + ".part");
    std::ofstream(part, std::ios::binary).put(0);
    fs::resize_file(part, 1048576);
    mod.files.clear();
    mod.mode = registry::DownloadMode::tokens;
    mod.api = target->api;
    const std::string package = "/v1/p/" + stem;
    const std::string result = "/api/v1/downloads/mod-dl/result";
    fixture.server.override_next(
        "/api/v1/downloads",
        json(
            201,
            R"({"download":"mod-dl","expires":"2026-02-01T00:00:00Z","url":")" +
                fixture.server.url(package) + R"("})"
        )
    );
    fixture.server.override_next(result, json(204, ""));
    fixture::Reply range;
    range.status = 206;
    range.headers.push_back({"Content-Range", "bytes 1048576-2097152/2097154"});
    range.body.resize(1048577);
    range.piece_bytes = 1048576;
    range.piece_delay_ms = 30000;
    fixture.server.override_next(package, std::move(range));
    const auto resume = queue.queue(mod, content::DownloadReason::install, nullptr);
    OA_CHECK(resume.has_value());
    if (!resume)
        return;
    OA_CHECK(until([&] { return queue.view().back().done == 2097152; }));
    queue.cancel(*resume);
    OA_CHECK(until([&] { return !fixture.bodies(result).empty(); }));
    const auto replies = fixture.bodies(result);
    OA_CHECK(
        replies.size() == 1 && replies.front().find(R"("result":"cancelled")") != std::string::npos
    );
    OA_CHECK(queue.view().back().state == content::DownloadState::cancelled);
    OA_CHECK(queue.view().back().failure == content::DownloadFailure::none);
    OA_CHECK(!fs::exists(content::downloads_folder(options.data_folder) / stem));
    std::error_code error;
    OA_CHECK(fs::file_size(part, error) == 2097152);
    OA_CHECK(fs::remove(part));
}

void exercise(Registry& registry, const Demo& demo, bool kingdoms) {
    auto& server = registry.server;
    const auto cache = content::downloads_folder(registry.data);
    fs::create_directories(cache);
    // A damaged Library queue must be left alone, even at startup.
    const Bytes saved{'o', 'l', 'd'};
    std::ofstream(cache / "queue.yaml") << "old";
    std::atomic<bool> read_queue{false};
    auto downloads = registry.downloads;
    downloads.log_context = &read_queue;
    downloads.log = [](void* context, std::string_view line) {
        if (line.find("saved download queue") != std::string_view::npos)
            static_cast<std::atomic<bool>*>(context)->store(true);
    };
    server.clear_log();
    registry.issue(demo);
    registry.options.game_id = kingdoms ? "kingdoms" : "totala";
    content::Service service(registry.options);
    service.start();
    const auto download = [&](DemoRelease release) {
        return content::DemoDownload(
            service, downloads, registry.player, registry.preferences, release, "ridge"
        );
    };
    auto task = download(demo.release);
    screen::Model model;
    model.offers_pick_folder = model.offers_pick_files = true;
    OA_CHECK(until([&] {
        task.update(model);
        return !task.busy();
    }));
    OA_CHECK(model.offers_demo_download && !model.downloading_demo);
    if (!model.offers_demo_download)
        return;
    OA_CHECK(registry.bodies("/api/v1/downloads").empty());
    OA_CHECK(service.snapshot()->entries.size() == 1);
    auto mismatch = demo.release;
    ++mismatch.installer_size;
    auto wrong_size = download(mismatch);
    OA_CHECK(wrong_size.poll() && !wrong_size.offered());
    mismatch = demo.release;
    mismatch.installer_sha256.front() ^= 1;
    auto wrong_hash = download(mismatch);
    OA_CHECK(wrong_hash.poll() && !wrong_hash.offered());
    auto switched_off = download(demo.release);
    OA_CHECK(switched_off.poll() && switched_off.offered());
    const auto previous = prefs::load(registry.preferences);
    auto off = previous;
    content::turn_install_id_off(off, "ridge");
    prefs::save(registry.preferences, off);
    auto disabled = download(demo.release);
    screen::Model local = model;
    OA_CHECK(
        disabled.update(local) && !local.offers_demo_download && local.offers_pick_files &&
        local.offers_pick_folder
    );
    disabled.start("en");
    OA_CHECK(!disabled.busy());
    switched_off.start("en");
    OA_CHECK(!switched_off.busy() && !switched_off.offered());
    OA_CHECK(switched_off.update(local) && !local.offers_demo_download);
    OA_CHECK(local.demo_download_status == "Demo downloads are off.");
    OA_CHECK(!switched_off.update(local));
    OA_CHECK(registry.bodies("/api/v1/downloads").empty());
    prefs::save(registry.preferences, previous);

    auto unavailable = registry.downloads;
    unavailable.data_folder.clear();
    content::DemoDownload no_cache(
        service, unavailable, registry.player, registry.preferences, demo.release, "ridge"
    );
    OA_CHECK(no_cache.poll() && no_cache.offered());
    no_cache.start("en");
    OA_CHECK(no_cache.update(local) && local.offers_demo_download && !local.downloading_demo);
    OA_CHECK(local.demo_download_status == "The demo download could not start.");
    OA_CHECK(registry.bodies("/api/v1/downloads").empty());

    const auto folder = registry.player / "Games" / (kingdoms ? "kingdoms-demo" : "totala-demo");
    const auto archive = folder / (kingdoms ? "demo.hpi" : "TADemo.hpi");
    const auto part = cache / (demo.hex + ".installer.part");
    const auto final = cache / (demo.hex + ".installer");
    server.override_next(
        "/api/v1/downloads",
        json(
            428,
            R"({"error":"challenge_required","message":"confirm you are a person",)"
            R"("challenge":{"code":"HXQ7-4KP2","verify":"https://downloads.example.net/verify?c=HXQ7-4KP2",)"
            R"("expires":"2026-02-01T00:00:00Z","poll":3}})"
        )
    );
    task.start("en");
    OA_CHECK(until([&] {
        task.update(model);
        return !task.busy() || model.demo_download_status.find("HXQ7-4KP2") != std::string::npos;
    }));
    OA_CHECK(model.downloading_demo && !model.offers_demo_download);
    OA_CHECK(model.demo_download_status.find("downloads.example.net/verify") != std::string::npos);
    task.cancel();
    OA_CHECK(task.update(model) && !task.busy() && model.offers_demo_download);
    OA_CHECK(model.demo_download_status.empty() && !fs::exists(folder));
    OA_CHECK(registry.bodies(demo.path).empty());

    const auto run = [&](content::DemoDownload& job, std::string_view outcome) {
        server.clear_log();
        job.start("fr");
        OA_CHECK(job.downloading());
        if (!job.downloading())
            return;
        OA_CHECK(until([&] {
            job.update(model);
            return !job.busy();
        }));
        OA_CHECK(until([&] {
            return !registry.bodies("/api/v1/downloads/ridge-dl/result").empty();
        }));
        const auto results = registry.bodies("/api/v1/downloads/ridge-dl/result");
        OA_CHECK(results.size() == 1 && results.front().find(outcome) != std::string::npos);
        const auto keys = registry.bodies("/api/v1/downloads");
        const auto id = content::read_install_id(prefs::load(registry.preferences), "ridge");
        OA_CHECK(id.state == content::InstallIdState::on);
        if (!previous.empty())
            OA_CHECK(id.text == content::read_install_id(previous, "ridge").text);
        const auto expected = R"({"install":")" + id.text + R"(","package":")" +
                              std::string(demo.release.folder_name) +
                              R"(","kind":"installer","release":1,"sha256":")" + demo.hex +
                              R"(","engine":")" + std::string(content::engine_version()) +
                              R"(","platform":")" + std::string(content::platform_name()) +
                              R"(","arch":")" + std::string(content::arch_name()) +
                              R"(","language":"fr","reason":"install"})";
        OA_CHECK(keys.size() == 1 && keys.front() == expected);
    };
    fixture::Reply wrong;
    wrong.body = demo.installer;
    wrong.body.back() ^= 1;
    server.override_next(demo.path, wrong, 2);
    run(task, "failed");
    OA_CHECK(registry.bodies(demo.path).size() == 2);
    OA_CHECK(
        model.offers_demo_download &&
        model.demo_download_status.find("promised") != std::string::npos
    );
    OA_CHECK(!fs::exists(part) && !fs::exists(final) && !fs::exists(folder));
    wrong.body.pop_back();
    server.override_next(demo.path, wrong, 2);
    run(task, "failed");
    OA_CHECK(registry.bodies(demo.path).size() == 2);
    OA_CHECK(!fs::exists(part) && !fs::exists(final) && !fs::exists(folder));
    // The response must give the catalogue length even if the server closes the connection.
    wrong.no_length = true;
    server.override_next(demo.path, wrong, 2);
    run(task, "failed");
    OA_CHECK(registry.bodies(demo.path).size() == 2);
    OA_CHECK(!fs::exists(part) && !fs::exists(final) && !fs::exists(folder));
    if (!kingdoms) {
        // The server completes a valid range but omits the rest of the installer.
        // Start over from zero, and refuse the second short response.
        std::ofstream(part, std::ios::binary)
            .write(reinterpret_cast<const char*>(demo.installer.data()), 1048576);
        fixture::Reply range;
        range.status = 206;
        range.headers.push_back(
            {"Content-Range", "bytes 1048576-1048583/" + std::to_string(demo.installer.size())}
        );
        range.body.assign(demo.installer.begin() + 1048576, demo.installer.begin() + 1048584);
        server.override_next(demo.path, std::move(range));
        server.override_next(demo.path, wrong);
        run(task, "failed");
        std::vector<std::string> ranges;
        for (const auto& request : server.requests()) {
            if (request.target == demo.path) {
                const auto* header = request.header("Range");
                ranges.emplace_back(header ? *header : "");
            }
        }
        OA_CHECK(ranges == std::vector<std::string>({"bytes=1048576-", ""}));
        OA_CHECK(
            model.demo_download_status.find("size the catalogue promised") != std::string::npos
        );
        OA_CHECK(!fs::exists(part) && !fs::exists(final) && !fs::exists(folder));
    }
    mismatch = demo.release;
    mismatch.archive_sha256.front() ^= 1;
    auto bad_archive = download(mismatch);
    bad_archive.poll();
    run(bad_archive, "failed");
    OA_CHECK(!fs::exists(archive) && !fs::exists(folder / ".oa-content"));
    OA_CHECK(fs::remove(final));
    if (!kingdoms) {
        fixture::Reply cut;
        cut.body = demo.installer;
        cut.cut_after = 1048600;
        server.override_next(demo.path, std::move(cut));
    }
    run(task, "installed");
    if (!kingdoms) {
        bool resumed = false;
        for (const auto& request : server.requests()) {
            const auto* range = request.header("Range");
            if (range && *range == "bytes=1048576-")
                resumed = true;
        }
        OA_CHECK(resumed);
    }
    OA_CHECK(
        !model.downloading_demo && !model.offers_demo_download && model.demo_download_status.empty()
    );
    OA_CHECK(task.installed() == folder && model.demo);
    OA_CHECK(model.uses_bytes == demo.release.archive_size);
    OA_CHECK(
        model.ready_summary ==
        (kingdoms ? "Total Annihilation: Kingdoms demo" : "Total Annihilation demo")
    );
    OA_CHECK(!fs::exists(part) && read_bytes(final) == demo.installer);
    cancel_during_unpack(registry, *service.snapshot(), demo);
    OA_CHECK(content::downloaded_bytes(cache) == demo.installer.size());
    OA_CHECK(content::empty_downloads(cache, {}).removed_bytes == demo.installer.size());
    OA_CHECK(archive_matches(archive, demo.release));
    const auto record = read_content_record(folder / ".oa-content", nullptr);
    OA_CHECK(record.bundle_id == demo.release.folder_name && record.files.size() == 1);
    OA_CHECK(!read_queue.load() && read_bytes(cache / "queue.yaml") == saved);
    OA_CHECK(fs::remove(cache / "queue.yaml"));
}

void offline(Registry& registry, DemoRelease release) {
    registry.server.stop();
    // A recent catalogue can still show the demo. A failed key request must
    // leave both local choices available, even after a failed refresh.
    content::Service cached(registry.options);
    cached.start();
    content::DemoDownload retry(
        cached, registry.downloads, registry.player, registry.preferences, release, "ridge"
    );
    screen::Model choices;
    choices.offers_pick_files = choices.offers_pick_folder = true;
    OA_CHECK(retry.update(choices) && choices.offers_demo_download);
    cached.refresh(content::RefreshReason::check_now);
    OA_CHECK(until([&] {
        retry.update(choices);
        return !retry.busy();
    }));
    OA_CHECK(choices.demo_download_status.find("could not be reached") != std::string::npos);
    OA_CHECK(choices.offers_demo_download);
    retry.start("en");
    OA_CHECK(until([&] {
        retry.update(choices);
        return !retry.busy();
    }));
    OA_CHECK(!choices.demo_download_status.empty() && retry.installed().empty());
    OA_CHECK(choices.offers_pick_files && choices.offers_pick_folder && !choices.downloading_demo);

    registry.options.data_folder = registry.root / "offline";
    content::Service service(registry.options);
    service.start();
    content::DemoDownload task(
        service, registry.downloads, registry.player, registry.preferences, kingdoms_demo, "ridge"
    );
    screen::Model model;
    model.offers_pick_files = model.offers_pick_folder = true;
    OA_CHECK(until([&] {
        task.update(model);
        return !task.busy();
    }));
    OA_CHECK(model.demo_download_status.find("could not be reached") != std::string::npos);
    OA_CHECK(!model.offers_demo_download && model.offers_pick_files && model.offers_pick_folder);
}
} // namespace

int main(int argc, char** argv) {
    using oa::platform::GameId;
    const auto shipped = content::DemoSource::shipped();
    OA_CHECK(shipped.builtin_folder.filename() == "registries" && shipped.registry == "coreprime");
    OA_CHECK(
        shipped.release(GameId::totala).installer_size == 21540864 &&
        shipped.release(GameId::kingdoms).installer_size == 45315072
    );
    const Demo ta(demo_1997, argc >= 2 ? argv[1] : nullptr);
    const Demo kingdoms(kingdoms_demo, argc == 3 ? argv[2] : nullptr);
    OA_CHECK(ta.installer.size() >= 1048600);
    OA_CHECK(!kingdoms.installer.empty());
    if (ta.installer.size() >= 1048600 && !kingdoms.installer.empty()) {
        Registry registry(ta, kingdoms);
        added_registry(registry, ta.release);
        exercise(registry, ta, false);
        exercise(registry, kingdoms, true);
        offline(registry, kingdoms.release);
        // Opening and closing an idle Library queue after the demo must
        // not create a queue file just because the cache folder exists.
        {
            content::Downloads library(registry.downloads);
            library.start(content::Snapshot{});
        }
        OA_CHECK(!fs::exists(content::downloads_folder(registry.data) / "queue.yaml"));
    }
    return oa::test::check_exit_status();
}
