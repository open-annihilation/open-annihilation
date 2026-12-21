// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Logs in to a live War Room, then leaves. Skips when OA_BY_LIVE_SERVER,
// OA_BY_USER or OA_BY_PASSWORD is unset. A set account and a silent service
// is a failure.
#include "oa/boneyards/kingdoms_warroom.hpp"

#include "oa/boneyards_test/live_server.hpp"
#include "oa/platform/system.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>

namespace {

constexpr int kSkipped = 77;
constexpr auto kLimit = std::chrono::seconds(110);
constexpr auto kPace = std::chrono::milliseconds(20);
constexpr std::string_view kDisconnected = "War Room: session disconnected.";
constexpr std::string_view kDossier = "War Room: dossier loaded";
constexpr std::string_view kClosed = "War Room: session closed.";

using oa::boneyards::SessionLevel;
using oa::boneyards::kingdoms_warroom::SessionConfig;
using oa::boneyards::kingdoms_warroom::WarRoomSession;

/// Replaces account names in text and drops a password if one was printed.
std::string redact(std::string text) {
    const auto replace = [&](const std::optional<std::string>& value, std::string_view with) {
        if (!value || value->empty())
            return;
        for (auto at = text.find(*value); at != std::string::npos; at = text.find(*value, at)) {
            text.replace(at, value->size(), with);
            at += with.size();
        }
    };
    const auto user = oa::platform::environment_value("OA_BY_USER");
    const auto joiner = oa::platform::environment_value("OA_BY_JOIN_USER");
    replace(user, "<user>");
    replace(joiner, "<joiner>");
    const auto blank_secret = [&](const std::optional<std::string>& secret) {
        if (!secret || secret->empty())
            return;
        if ((user && *secret == *user) || (joiner && *secret == *joiner))
            return;
        replace(secret, "");
    };
    blank_secret(oa::platform::environment_value("OA_BY_PASSWORD"));
    blank_secret(oa::platform::environment_value("OA_BY_JOIN_PASSWORD"));
    return text;
}

/// Prints one captured line with the account name removed.
void print_line(const std::string& captured, std::string_view prefix) {
    const auto at = captured.find(prefix);
    if (at == std::string::npos)
        return;
    const auto end = captured.find('\n', at);
    std::cout << redact(
                     captured.substr(at, end == std::string::npos ? std::string::npos : end - at)
                 )
              << '\n';
}

/// Holds standard output until release, so a failure can print one line of its own.
class Capture {
  public:

    Capture() : previous_(std::cout.rdbuf(buffer_.rdbuf())) {}

    ~Capture() { release(); }

    void release() {
        if (previous_ != nullptr)
            std::cout.rdbuf(previous_);
        previous_ = nullptr;
    }

    [[nodiscard]] std::string text() const { return buffer_.str(); }

  private:

    std::ostringstream buffer_;
    std::streambuf* previous_{};
};

} // namespace

int main() {
    const auto server = oa::platform::environment_value("OA_BY_LIVE_SERVER");
    const auto user = oa::platform::environment_value("OA_BY_USER");
    const auto password = oa::platform::environment_value("OA_BY_PASSWORD");
    if (!server || server->empty() || !user || user->empty() || !password || password->empty()) {
        std::cout << "skipped: set OA_BY_LIVE_SERVER, OA_BY_USER and OA_BY_PASSWORD to log in to "
                     "a live server\n";
        return kSkipped;
    }

    const auto folder =
        std::filesystem::temp_directory_path() /
        ("kingdoms-warroom-live-login-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ignored;
    std::filesystem::create_directories(folder, ignored);

    struct Remove {
        std::filesystem::path path;

        ~Remove() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } remove{folder};

    const char* failure = nullptr;
    SessionLevel session_level = SessionLevel::offline;
    std::string session_status;
    SessionConfig config;
    if (const auto install = oa::platform::environment_value("OA_KINGDOMS_GAME_DIR"))
        config.install_dir = *install;
    config.player_folder = folder.string();
    config.server_list = oa::boneyards_test::live_server_list(*server, folder / "servers.byd");
    if (config.server_list.empty())
        failure = "the server list could not be written";

    Capture capture;
    {
        WarRoomSession session;
        std::string error;
        if (failure == nullptr && (!session.configure(config, &error) || !session.open(&error)))
            failure = "the War Room did not open";
        const std::string account = *user;
        const std::string secret = *password;
        if (failure == nullptr &&
            session.login({account.c_str(), secret.c_str(), false, nullptr}) ==
                oa::boneyards::ServiceResult::not_connected)
            failure = "login was refused before it started";

        const auto deadline = std::chrono::steady_clock::now() + kLimit;
        uint32_t clock = 0;
        bool dossier = false;
        while (failure == nullptr && std::chrono::steady_clock::now() < deadline) {
            session.pump(clock);
            clock += 20;
            const std::string text = capture.text();
            if (text.find(kDisconnected) != std::string::npos) {
                failure = "War Room: session disconnected.";
                break;
            }
            if (text.find("Could not reach") != std::string::npos ||
                text.find("Unable to connect") != std::string::npos ||
                text.find("Server Not responding") != std::string::npos ||
                text.find("Unable to login") != std::string::npos) {
                failure = "the service refused the login";
                break;
            }
            if (text.find(kDossier) != std::string::npos &&
                session.status().record.level == SessionLevel::dossier_loaded) {
                dossier = true;
                break;
            }
            std::this_thread::sleep_for(kPace);
        }
        if (failure == nullptr && !dossier)
            failure = "the service did not send a dossier";
        if (failure == nullptr)
            session.leave();
        bool closed = false;
        while (failure == nullptr && std::chrono::steady_clock::now() < deadline) {
            session.pump(clock);
            clock += 20;
            const std::string text = capture.text();
            if (text.find(kDisconnected) != std::string::npos) {
                failure = "War Room: session disconnected.";
                break;
            }
            if (text.find(kClosed) != std::string::npos &&
                session.status().record.level == SessionLevel::offline &&
                !session.status().closing) {
                closed = true;
                break;
            }
            std::this_thread::sleep_for(kPace);
        }
        if (failure == nullptr && !closed)
            failure = "the session did not close";
        session_level = session.status().record.level;
        session_status = session.status().last_status;
    }
    const auto level = session_level;
    const std::string status_text = session_status;
    const std::string text = capture.text();
    capture.release();
    if (failure != nullptr) {
        std::cout << failure << '\n';
        std::cout << "session level " << static_cast<int>(level) << '\n';
        if (!status_text.empty())
            std::cout << "login status " << redact(status_text) << '\n';
        std::istringstream lines(redact(text));
        std::string line;
        while (std::getline(lines, line)) {
            if (line.find("War Room:") != std::string::npos)
                std::cout << line << '\n';
        }
        return 1;
    }
    print_line(text, kDossier);
    print_line(text, kClosed);
    return 0;
}
