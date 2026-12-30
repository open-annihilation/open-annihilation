// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Signed local catalogue and installers shared by the queue and window checks.
#pragma once

#include "oa/app/content/demo_download.hpp"
#include "oa/app/content/download_api.hpp"
#include "oa/app/content/settings.hpp"
#include "oa/base/signing/ed25519.hpp"
#include "oa/base/threads.hpp"
#include "oa/data/catalogue/check.hpp"
#include "oa/netgame/http_fixture/server.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"
#include "oa/test/demo_cabinet.hpp"
#include "oa/test/pe_image.hpp"
#include "oa/test/scratch_directory.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iterator>
#include <memory>

namespace {
using namespace oa::app;
namespace screen = oa::ui::game_files;
namespace fixture = oa::netgame::http_fixture;
namespace signing = oa::base::signing;
namespace sha = oa::base::sha256;
namespace registry = oa::data::registry;
namespace prefs = oa::platform::preferences;
using Bytes = std::vector<uint8_t>;

/// The fixture clock, 1 January 2026.
int64_t now() {
    return 1767225600;
}

/// Polls the worker up to a wall-clock bound.
bool until(auto ready) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (!ready()) {
        if (std::chrono::steady_clock::now() >= end)
            return false;
        oa::base::threads::sleep_ms(5);
    }
    return true;
}

/// Reads the exact file bytes.
Bytes read_bytes(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

struct Demo {
    DemoRelease release;
    Bytes installer;
    std::string hex;
    std::string path;

    /// Checks the published installer or builds a small one.
    Demo(DemoRelease pins, const char* file, std::size_t padding = 0) : release(pins) {
        if (file) {
            installer = read_bytes(oa::platform::path_from_utf8(file));
            OA_CHECK(installer.size() == pins.installer_size);
            OA_CHECK(sha::digest_of(installer) == pins.installer_sha256);
        } else {
            if (pins.zipped_cabinet) {
                oa::test::DemoCabinet cabinet;
                // Leave room for a whole step before the last byte arrives.
                cabinet.volume.resize(cabinet.volume.size() + padding);
                installer = cabinet.installer();
            } else {
                installer = oa::test::pe_image::build({{"ADD", 130, 1033, {'a', 'b', 'c'}}}).bytes;
                // Allow a whole download step to survive a cut.
                installer.resize(2u << 20);
            }
            release.installer_size = installer.size();
            release.installer_sha256 = sha::digest_of(installer);
            release.archive_size = 3;
            release.archive_sha256 =
                sha::parse_hex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
                    .value();
        }
        const auto text = sha::to_hex(release.installer_sha256);
        hex.assign(text.begin(), text.end());
        path = "/v1/p/" + hex + ".installer";
    }

    /// Names the installer in the signed catalogue.
    std::string entry() const {
        const std::string id(release.folder_name);
        const std::string version = release.zipped_cabinet ? "2.0" : "1997";
        return R"({"kind":"installer","id":")" + id + R"(","name":"Demo","version":")" + version +
               R"(","release":1,"supportedGames":[")" + id + R"("],"size":)" +
               std::to_string(installer.size()) + R"(,"sha256":")" + hex + R"(","file":")" + path +
               R"("})";
    }
};

/// Encodes a download API answer.
fixture::Reply json(int status, const std::string& body) {
    fixture::Reply reply;
    reply.status = status;
    reply.headers.push_back({"Content-Type", "application/json"});
    reply.body.assign(body.begin(), body.end());
    return reply;
}

struct Registry {
    fs::path root = oa::test::make_scratch_directory("demo-download");
    fs::path preferences = root / "preferences";
    fs::path player = root / "player";
    fs::path data = root / "data";
    fixture::Server server;
    content::ServiceOptions options;
    content::DownloadsOptions downloads;
    Bytes listed; ///< the catalogue's bytes

    /// Serves the catalogue, detached signature and unchanged files.
    Registry(const Demo& ta, const Demo& kingdoms, const std::string& extra = {}) {
        std::string error;
        OA_CHECK(server.start(&error));
        registry::Descriptor descriptor;
        descriptor.id = "ridge";
        descriptor.name = "Ridge";
        descriptor.catalogue =
            oa::formats::url::parse_http_url(server.url("/v1/catalogue.json")).value();
        descriptor.api = oa::formats::url::parse_http_url(server.url("/api/v1"));
        descriptor.mode = registry::DownloadMode::tokens;
        descriptor.install_id = registry::InstallIdUse::required;
        signing::SecretKey secret{};
        registry::RegistryKey key;
        key.id = "demo-key";
        signing::key_pair_from_seed(std::array<uint8_t, 32>{}, secret, key.key);
        descriptor.keys.push_back(key);
        options.player_folder = player;
        options.data_folder = data;
        options.builtin_folder = root / "registries";
        options.clock = now;
        downloads.data_folder = data;
        downloads.clock = now;
        downloads.retry_base_ms = 1;
        fs::create_directories(options.builtin_folder);
        std::ofstream(options.builtin_folder / "ridge.yaml")
            << registry::descriptor_text(descriptor);
        const std::string catalogue =
            R"({"catalogue":1,"registry":"ridge","sequence":1,"generated":"2026-01-01T00:00:00Z",)"
            R"("expires":"2026-02-01T00:00:00Z","packages":[)" +
            ta.entry() + "," + kingdoms.entry() + extra + "]}";
        const Bytes bytes(catalogue.begin(), catalogue.end());
        listed = bytes;
        const auto signature =
            oa::data::catalogue::signature_file_text({key.id, signing::sign(secret, bytes)});
        secret.fill(0);
        server.serve_bytes("/v1/catalogue.json", bytes, "application/json");
        server.serve_bytes(
            "/v1/catalogue.json.sig", Bytes(signature.begin(), signature.end()), "text/plain"
        );
        server.handle("POST", "/api/v1/downloads/ridge-dl/result", [](const auto&) {
            return json(204, "");
        });
        for (const auto* demo : {&ta, &kingdoms})
            server.serve_bytes(demo->path, demo->installer);
    }

    /// Joins the server before discarding the cache.
    ~Registry() {
        server.stop();
        fs::remove_all(root);
    }

    /// Issues a download key for this demo.
    void issue(const Demo& demo) {
        const auto body = R"({"download":"ridge-dl","expires":"2026-02-01T00:00:00Z","url":")" +
                          server.url(demo.path) + R"("})";
        server.handle("POST", "/api/v1/downloads", [body](const auto&) { return json(201, body); });
    }

    /// Holds the next catalogue back, so a player can press again before it comes.
    void list_slowly() {
        fixture::Reply reply;
        reply.headers.push_back({"Content-Type", "application/json"});
        reply.body = listed;
        reply.head_delay_ms = 3000;
        server.override_next("/v1/catalogue.json", std::move(reply));
    }

    /// Asks once for the check that the player is a person, and has its
    /// answer at the third look.
    ///
    /// @param answer "solved", or "expired" for a check that ran out
    void ask_for_check(const std::string& answer = "solved") {
        server.override_next(
            "/api/v1/downloads",
            json(
                428,
                R"({"error":"challenge_required","message":"confirm you are a person",)"
                R"("challenge":{"code":"HXQ7-4KP2","verify":"https://downloads.example.net/verify?c=HXQ7-4KP2",)"
                R"("expires":"2026-02-01T00:00:00Z","poll":1}})"
            )
        );
        server.handle(
            "GET",
            "/api/v1/challenges/HXQ7-4KP2",
            // The server calls a copy, so the count is shared.
            [answer, looks = std::make_shared<std::atomic<int>>(0)](const auto&) {
                const std::string state = ++*looks < 3 ? "pending" : answer;
                return json(
                    200,
                    R"({"code":"HXQ7-4KP2","state":")" + state +
                        R"(","expires":"2026-02-01T00:00:00Z"})"
                );
            }
        );
    }

    /// Pauses after each full step so a screen can show and cancel the download.
    void issue_slow(const Demo& demo) {
        issue(demo);
        fixture::Reply reply;
        reply.body = demo.installer;
        reply.piece_bytes = content::download_step_bytes;
        reply.piece_delay_ms = 12000;
        server.override_next(demo.path, std::move(reply));
    }

    /// Returns all request bodies for one path.
    std::vector<std::string> bodies(std::string_view path) {
        std::vector<std::string> result;
        for (const auto& request : server.requests()) {
            if (request.method == "GET")
                OA_CHECK(request.body.empty());
            if (request.target == path)
                result.emplace_back(request.body.begin(), request.body.end());
        }
        return result;
    }
};

} // namespace
