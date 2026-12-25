// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// When a check is due, which feed a channel reads, when a check may be
// reported, and one check against a feed served on 127.0.0.1. The keys are
// made from fixed seeds. Nothing is fetched from a publisher.

#include "oa/app/update/check.hpp"
#include "oa/app/update/checker.hpp"

#include "oa/base/signing/ed25519.hpp"
#include "oa/base/threads.hpp"
#include "oa/data/catalogue/check.hpp"
#include "oa/netgame/http/client.hpp"
#include "oa/netgame/http_fixture/server.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace update = oa::app::update;
namespace signing = oa::base::signing;
namespace catalogue = oa::data::catalogue;
namespace fixture = oa::netgame::http_fixture;
namespace http = oa::netgame::http;

constexpr std::string_view kSha =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

/// A feed and the signature a test key made over its exact bytes.
struct SignedFeed {
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> signature;
    std::string key_id;
    std::string key_text;
};

/// A scratch folder removed when the case ends.
struct Scratch {
    fs::path path;

    explicit Scratch(std::string_view name) {
        const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
        path = fs::temp_directory_path() /
               (std::string("oa-v03-") + std::string(name) + "-" + std::to_string(ticks));
        fs::create_directories(path);
    }

    ~Scratch() {
        std::error_code error;
        fs::remove_all(path, error);
    }
};

/// Signs `json` with a key derived from a fixed seed. The seed and the secret are wiped.
SignedFeed sign_text(std::string_view json, std::string_view key_id, uint8_t fill) {
    std::array<uint8_t, 32> seed{};
    seed.fill(fill);
    signing::SecretKey secret{};
    signing::PublicKey public_key{};
    signing::key_pair_from_seed(seed, secret, public_key);
    seed.fill(0);
    SignedFeed signed_feed;
    signed_feed.bytes.assign(json.begin(), json.end());
    const signing::Signature signature = signing::sign(secret, signed_feed.bytes);
    secret.fill(0);
    const std::string text =
        catalogue::signature_file_text(catalogue::SignatureLine{std::string(key_id), signature});
    signed_feed.signature.assign(text.begin(), text.end());
    signed_feed.key_id = std::string(key_id);
    signed_feed.key_text = std::string(signing::public_key_text(public_key).view());
    return signed_feed;
}

/// One release of a channel's feed, with one package.
std::string
feed_json(int64_t release, std::string_view package, std::string_view channel = "stable") {
    std::string json = R"({"feed":1,"channel":")";
    json += channel;
    json += R"(","releases":[{"release":)";
    json += std::to_string(release);
    json += R"(,"version":"9.9.9","date":"2026-10-25","from":"0.0.1","packages":{")";
    json += package;
    json += R"(":{"file":"engine.zip","size":1,"sha256":")";
    json += kSha;
    json += R"(","mirrors":["http://127.0.0.1/v1/engine/"]}}}]})";
    return json;
}

/// Reads a file whole.
std::vector<uint8_t> read_file(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return {};
    in.seekg(0, std::ios::end);
    const auto length = in.tellg();
    if (length < 0)
        return {};
    std::vector<uint8_t> bytes(static_cast<std::size_t>(length));
    in.seekg(0);
    if (!bytes.empty())
        in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!in)
        return {};
    return bytes;
}

/// Waits until `ready` is true of the snapshot, or the time runs out.
bool wait_until(
    update::Checker& checker, bool (*ready)(const update::CheckSnapshot&), int milliseconds
) {
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (std::chrono::steady_clock::now() < deadline) {
        if (ready(checker.snapshot()))
            return true;
        oa::base::threads::sleep_ms(20);
    }
    return ready(checker.snapshot());
}

bool is_offered(const update::CheckSnapshot& shot) {
    return shot.state == update::CheckState::offered;
}

bool is_current(const update::CheckSnapshot& shot) {
    return shot.state == update::CheckState::up_to_date;
}

bool is_failed(const update::CheckSnapshot& shot) {
    return shot.state == update::CheckState::failed;
}

bool is_cancelled(const update::CheckSnapshot& shot) {
    return shot.state == update::CheckState::cancelled;
}

void schedule() {
    constexpr int64_t now = 1'700'000'000;
    constexpr int64_t hour = update::check_interval_seconds;
    OA_CHECK(hour == 3600);
    // The server was reached a minute ago. The first of a run still checks,
    // and only at the main menu.
    OA_CHECK(update::check_due(update::CheckMode::automatically, now - 60, std::nullopt, now));
    OA_CHECK(
        update::automatic_check_starts(
            update::CheckMode::automatically,
            now - 60,
            std::nullopt,
            now,
            update::CheckPlace::menu,
            false
        )
    );
    OA_CHECK(!update::automatic_check_starts(
        update::CheckMode::automatically,
        now - 60,
        std::nullopt,
        now,
        update::CheckPlace::match,
        false
    ));
    OA_CHECK(!update::automatic_check_starts(
        update::CheckMode::automatically,
        now - 60,
        std::nullopt,
        now,
        update::CheckPlace::elsewhere,
        false
    ));
    // Not again until an hour after this run's check began.
    OA_CHECK(!update::check_due(update::CheckMode::automatically, now - 60, now, now));
    OA_CHECK(!update::check_due(update::CheckMode::automatically, now - 60, now - (hour - 1), now));
    OA_CHECK(update::check_due(update::CheckMode::automatically, now - 60, now - hour, now));
    // A clock set back does not wait out the hour.
    OA_CHECK(update::check_due(update::CheckMode::automatically, std::nullopt, now + 1, now));
    // The next check, an hour later, at a menu and during a match.
    OA_CHECK(
        update::automatic_check_starts(
            update::CheckMode::automatically,
            now - 60,
            now - hour,
            now,
            update::CheckPlace::menu,
            false
        )
    );
    OA_CHECK(
        update::automatic_check_starts(
            update::CheckMode::automatically,
            now - 60,
            now - hour,
            now,
            update::CheckPlace::match,
            false
        )
    );
    OA_CHECK(
        update::automatic_check_starts(
            update::CheckMode::automatically,
            now - 60,
            now - hour,
            now,
            update::CheckPlace::elsewhere,
            false
        )
    );
    // A release found during a match is shown only at the next main menu.
    OA_CHECK(update::update_notice_shows(update::CheckPlace::menu));
    OA_CHECK(!update::update_notice_shows(update::CheckPlace::match));
    OA_CHECK(!update::update_notice_shows(update::CheckPlace::elsewhere));
    // A failed check keeps its start time and is tried at the next hour, not
    // sooner, and not while that check is still running.
    OA_CHECK(!update::automatic_check_starts(
        update::CheckMode::automatically,
        now,
        now,
        now + (hour - 1),
        update::CheckPlace::menu,
        false
    ));
    OA_CHECK(!update::automatic_check_starts(
        update::CheckMode::automatically, now, now, now + hour, update::CheckPlace::match, true
    ));
    OA_CHECK(
        update::automatic_check_starts(
            update::CheckMode::automatically, now, now, now + hour, update::CheckPlace::match, false
        )
    );
    OA_CHECK(
        update::automatic_check_starts(
            update::CheckMode::automatically, now, now, now + hour, update::CheckPlace::menu, false
        )
    );
    // Only when I ask, and Never, are never automatic.
    OA_CHECK(!update::check_due(update::CheckMode::when_asked, std::nullopt, std::nullopt, now));
    OA_CHECK(!update::check_due(update::CheckMode::never, std::nullopt, std::nullopt, now));
    OA_CHECK(!update::automatic_check_starts(
        update::CheckMode::when_asked,
        std::nullopt,
        std::nullopt,
        now,
        update::CheckPlace::menu,
        false
    ));
    OA_CHECK(!update::automatic_check_starts(
        update::CheckMode::never, now - 90000, std::nullopt, now, update::CheckPlace::menu, false
    ));
    OA_CHECK(!update::automatic_check_starts(
        update::CheckMode::when_asked,
        now - 90000,
        now - 90000,
        now,
        update::CheckPlace::menu,
        false
    ));
    OA_CHECK(!update::automatic_check_starts(
        update::CheckMode::never, now - 90000, now - 90000, now, update::CheckPlace::match, false
    ));
}

void modes_round_trip() {
    oa::platform::preferences::Values values;
    OA_CHECK(update::read_check_mode(values) == update::CheckMode::automatically);
    OA_CHECK(!update::read_checked(values).has_value());
    for (const update::CheckMode mode :
         {update::CheckMode::automatically,
          update::CheckMode::when_asked,
          update::CheckMode::never}) {
        update::write_check_mode(values, mode);
        OA_CHECK(update::read_check_mode(values) == mode);
    }
    values["open-annihilation.update-check"] = "sometimes";
    OA_CHECK(update::read_check_mode(values) == update::CheckMode::automatically);
    update::write_checked(values, 42);
    OA_CHECK(update::read_checked(values) == 42);
    values["open-annihilation.update-checked"] = "nope";
    OA_CHECK(!update::read_checked(values).has_value());
    values["open-annihilation.update-checked"] = "42abc";
    OA_CHECK(!update::read_checked(values).has_value());
    values["open-annihilation.update-checked"] = "";
    OA_CHECK(!update::read_checked(values).has_value());
}

/// The channel's word, the launch option over Update channel, and the file
/// each channel reads: the published stable feed as it is, and the testing
/// feed beside it, or beside a test feed.
void channels_and_addresses() {
    oa::platform::preferences::Values values;
    OA_CHECK(update::read_channel(values) == update::Channel::stable);
    values["open-annihilation.update-channel"] = "testing";
    OA_CHECK(update::read_channel(values) == update::Channel::testing);
    for (const char* other : {"Testing", "preview", "", "stable"}) {
        values["open-annihilation.update-channel"] = other;
        OA_CHECK(update::read_channel(values) == update::Channel::stable);
    }
    OA_CHECK(update::channel_name(update::Channel::stable) == "stable");
    OA_CHECK(update::channel_name(update::Channel::testing) == "testing");
    OA_CHECK(update::parse_channel("testing") == update::Channel::testing);
    OA_CHECK(update::parse_channel("stable") == update::Channel::stable);
    OA_CHECK(!update::parse_channel("Testing").has_value());
    OA_CHECK(!update::parse_channel("").has_value());

    values["open-annihilation.update-channel"] = "testing";
    OA_CHECK(update::run_channel("", values) == update::Channel::testing);
    OA_CHECK(update::run_channel("stable", values) == update::Channel::stable);
    values.erase("open-annihilation.update-channel");
    OA_CHECK(update::run_channel("", values) == update::Channel::stable);
    OA_CHECK(update::run_channel("testing", values) == update::Channel::testing);

    // 0.8.12 and later read the second file of each channel; copies before
    // them read stable.json in the same folder.
    OA_CHECK(update::feed_address.ends_with("/v1/engine/stable-2.json"));
    OA_CHECK(update::feed_address.starts_with("https://"));
    OA_CHECK(update::Source{}.feed_url == update::feed_address);
    OA_CHECK(update::Source{}.channel == update::Channel::stable);
    OA_CHECK(
        update::channel_feed_address(update::feed_address, update::Channel::stable) ==
        update::feed_address
    );
    const std::string testing =
        update::channel_feed_address(update::feed_address, update::Channel::testing);
    const std::string_view published = update::feed_address;
    OA_CHECK(
        testing == std::string(published.substr(0, published.rfind('/') + 1)) + "testing-2.json"
    );
    OA_CHECK(
        update::channel_feed_address(
            "http://127.0.0.1:8123/v1/engine/stable-2.json", update::Channel::testing
        ) == "http://127.0.0.1:8123/v1/engine/testing-2.json"
    );
    OA_CHECK(
        update::channel_feed_address(
            "http://127.0.0.1:8123/v1/engine/stable-2.json", update::Channel::stable
        ) == "http://127.0.0.1:8123/v1/engine/stable-2.json"
    );
}

/// The time of the last report, and the hour before the next.
void pings_round_trip() {
    oa::platform::preferences::Values values;
    OA_CHECK(!update::read_pinged(values).has_value());
    update::write_pinged(values, 5000);
    OA_CHECK(update::read_pinged(values) == 5000);
    OA_CHECK(values["open-annihilation.update-pinged"] == "5000");
    values["open-annihilation.update-pinged"] = "soon";
    OA_CHECK(!update::read_pinged(values).has_value());
    values["open-annihilation.update-pinged"] = "";
    OA_CHECK(!update::read_pinged(values).has_value());

    constexpr int64_t now = 1'800'000'000;
    OA_CHECK(update::ping_due(std::nullopt, now));
    OA_CHECK(!update::ping_due(now, now));
    OA_CHECK(!update::ping_due(now - update::ping_interval_seconds + 1, now));
    OA_CHECK(update::ping_due(now - update::ping_interval_seconds, now));
    // A report in the future is a clock set back, and does not wait.
    OA_CHECK(update::ping_due(now + 600, now));
}

update::Source test_source(const fixture::Server& server, const SignedFeed& signed_feed) {
    update::Source source;
    source.feed_url = server.url("/v1/engine/stable-2.json");
    source.test = true;
    update::FeedKey key;
    key.id = signed_feed.key_id;
    key.text = signed_feed.key_text;
    source.keys.push_back(std::move(key));
    return source;
}

void serve(
    fixture::Server& server, const SignedFeed& signed_feed, std::string_view file = "stable-2.json"
) {
    const std::string path = "/v1/engine/" + std::string(file);
    server.serve_bytes(path, signed_feed.bytes, "application/json");
    server.serve_bytes(path + ".sig", signed_feed.signature, "text/plain");
}

bool agent_and_no_cookie(const fixture::LoggedRequest& request) {
    const std::string* agent = request.header("User-Agent");
    if (agent == nullptr || !agent->starts_with("OpenAnnihilation/"))
        return false;
    if (request.header("Cookie") != nullptr)
        return false;
    return request.target.find('?') == std::string::npos;
}

void offered_check(fixture::Server& server) {
    const update::ThisBuild built = update::this_build({});
    const SignedFeed signed_feed =
        sign_text(feed_json(built.release + 1, built.package), "test-pin", 0x21);
    serve(server, signed_feed);
    server.clear_log();
    Scratch scratch("offered");
    update::Checker checker(scratch.path);
    checker.start(test_source(server, signed_feed), built, false);
    OA_CHECK(wait_until(checker, is_offered, 5000));
    const update::CheckSnapshot shot = checker.snapshot();
    OA_CHECK(shot.state == update::CheckState::offered);
    OA_CHECK(shot.checked_at.has_value());
    OA_CHECK(shot.offer.release != nullptr);
    if (shot.offer.release != nullptr) {
        OA_CHECK(shot.offer.release->release == built.release + 1);
        OA_CHECK(shot.offer.release->version_text == "9.9.9");
    }
    OA_CHECK(read_file(scratch.path / "feed.json") == signed_feed.bytes);
    OA_CHECK(read_file(scratch.path / "feed.json.sig") == signed_feed.signature);
    const std::vector<fixture::LoggedRequest> requests = server.requests();
    OA_CHECK(requests.size() == 2);
    if (requests.size() == 2) {
        OA_CHECK(requests[0].method == "GET");
        OA_CHECK(requests[0].target == "/v1/engine/stable-2.json");
        OA_CHECK(requests[1].target == "/v1/engine/stable-2.json.sig");
        OA_CHECK(agent_and_no_cookie(requests[0]));
        OA_CHECK(agent_and_no_cookie(requests[1]));
    }
}

void current_check(fixture::Server& server) {
    const update::ThisBuild built = update::this_build({});
    const SignedFeed signed_feed =
        sign_text(feed_json(built.release, built.package), "test-pin", 0x21);
    serve(server, signed_feed);
    Scratch scratch("current");
    update::Checker checker(scratch.path);
    checker.start(test_source(server, signed_feed), built, false);
    OA_CHECK(wait_until(checker, is_current, 5000));
    const update::CheckSnapshot shot = checker.snapshot();
    OA_CHECK(shot.state == update::CheckState::up_to_date);
    OA_CHECK(shot.checked_at.has_value());
    OA_CHECK(shot.offer.way == oa::data::engine_feed::Way::none);
    OA_CHECK(read_file(scratch.path / "feed.json") == signed_feed.bytes);
}

void a_stored_feed_is_remembered(fixture::Server& server) {
    const update::ThisBuild built = update::this_build({});
    const SignedFeed signed_feed =
        sign_text(feed_json(built.release + 1, built.package), "test-pin", 0x21);
    serve(server, signed_feed);
    Scratch scratch("remembered");
    const update::Source source = test_source(server, signed_feed);
    {
        update::Checker checker(scratch.path);
        // Nothing is stored yet, so nothing is remembered.
        OA_CHECK(!checker.remember(source, built));
        OA_CHECK(checker.snapshot().state == update::CheckState::idle);
        checker.start(source, built, false);
        OA_CHECK(wait_until(checker, is_offered, 5000));
        // A checker that has run does not remember over its own result.
        OA_CHECK(!checker.remember(source, built));
    }
    server.clear_log();
    update::Checker next_start(scratch.path);
    OA_CHECK(next_start.remember(source, built));
    const update::CheckSnapshot shot = next_start.snapshot();
    OA_CHECK(shot.state == update::CheckState::offered);
    OA_CHECK(shot.remembered);
    OA_CHECK(!shot.checked_at.has_value());
    OA_CHECK(shot.offer.release != nullptr && shot.offer.release->release == built.release + 1);
    // Remembering makes no request.
    OA_CHECK(server.requests().empty());

    // A stored feed whose signature no longer verifies is not remembered.
    update::Source other = source;
    other.keys[0].text = sign_text("{}", "test-pin", 0x55).key_text;
    update::Checker refused(scratch.path);
    OA_CHECK(!refused.remember(other, built));
    OA_CHECK(refused.snapshot().state == update::CheckState::idle);
}

/// The testing channel reads testing-2.json beside the stable feed, and
/// offers the release the testing feed names. A player's Check now is
/// marked asked.
void testing_check(fixture::Server& server) {
    const update::ThisBuild built = update::this_build({});
    const SignedFeed stable = sign_text(feed_json(built.release, built.package), "test-pin", 0x21);
    const SignedFeed testing =
        sign_text(feed_json(built.release + 1, built.package, "testing"), "test-pin", 0x21);
    serve(server, stable);
    serve(server, testing, "testing-2.json");
    server.clear_log();
    Scratch scratch("testing");
    update::Checker checker(scratch.path);
    update::Source source = test_source(server, testing);
    source.channel = update::Channel::testing;
    source.feed_url = update::channel_feed_address(source.feed_url, source.channel);
    checker.start(source, built, true);
    OA_CHECK(wait_until(checker, is_offered, 5000));
    const update::CheckSnapshot shot = checker.snapshot();
    OA_CHECK(shot.state == update::CheckState::offered);
    OA_CHECK(shot.asked);
    OA_CHECK(shot.feed != nullptr && shot.feed->channel == "testing");
    OA_CHECK(shot.offer.release != nullptr && shot.offer.release->release == built.release + 1);
    OA_CHECK(read_file(scratch.path / "feed.json") == testing.bytes);
    const std::vector<fixture::LoggedRequest> requests = server.requests();
    OA_CHECK(requests.size() == 2);
    if (requests.size() == 2) {
        OA_CHECK(requests[0].target == "/v1/engine/testing-2.json");
        OA_CHECK(requests[1].target == "/v1/engine/testing-2.json.sig");
    }
}

/// A stable feed fetched for the testing channel is refused as
/// wrong_channel, and so is a testing feed fetched for the stable channel.
/// Neither is stored.
void wrong_channel_checks(fixture::Server& server) {
    const update::ThisBuild built = update::this_build({});
    const SignedFeed stable =
        sign_text(feed_json(built.release + 1, built.package), "test-pin", 0x21);
    const SignedFeed testing =
        sign_text(feed_json(built.release + 1, built.package, "testing"), "test-pin", 0x21);

    struct Case {
        const SignedFeed* served;
        update::Channel asked;
        const char* name;
    };

    const Case cases[] = {
        {&stable, update::Channel::testing, "stable-as-testing"},
        {&testing, update::Channel::stable, "testing-as-stable"},
    };
    for (const Case& one : cases) {
        const std::string file = std::string(update::channel_name(one.asked)) + "-2.json";
        serve(server, *one.served, file);
        Scratch scratch(one.name);
        update::Checker checker(scratch.path);
        update::Source source = test_source(server, *one.served);
        source.channel = one.asked;
        source.feed_url = update::channel_feed_address(source.feed_url, source.channel);
        checker.start(source, built, false);
        OA_CHECK(wait_until(checker, is_failed, 5000));
        const update::CheckSnapshot shot = checker.snapshot();
        OA_CHECK(shot.state == update::CheckState::failed);
        OA_CHECK(shot.failure == "wrong_channel");
        OA_CHECK(shot.failure_kind == update::CheckFailure::refused);
        std::error_code error;
        OA_CHECK(!fs::exists(scratch.path / "feed.json", error));
    }
}

/// Back on Stable while running a release only Testing offered: the stored
/// testing feed is not remembered, and the stable feed offers nothing until
/// it names a newer release, so nothing is put back.
void switching_back(fixture::Server& server) {
    update::ThisBuild built = update::this_build({});
    const int64_t testing_release = built.release + 1;
    const SignedFeed testing =
        sign_text(feed_json(testing_release, built.package, "testing"), "test-pin", 0x21);
    serve(server, testing, "testing-2.json");
    Scratch scratch("switching-back");
    update::Source testing_source = test_source(server, testing);
    testing_source.channel = update::Channel::testing;
    testing_source.feed_url =
        update::channel_feed_address(testing_source.feed_url, testing_source.channel);
    {
        update::Checker checker(scratch.path);
        checker.start(testing_source, built, false);
        OA_CHECK(wait_until(checker, is_offered, 5000));
    }
    // The copy installed that release, then the player chose Stable.
    built.release = testing_release;
    const update::Source stable_source = test_source(server, testing);
    update::Checker next_start(scratch.path);
    OA_CHECK(!next_start.remember(stable_source, built));
    OA_CHECK(next_start.snapshot().state == update::CheckState::idle);

    const SignedFeed older =
        sign_text(feed_json(testing_release - 1, built.package), "test-pin", 0x21);
    serve(server, older);
    next_start.start(stable_source, built, false);
    OA_CHECK(wait_until(next_start, is_current, 5000));
    OA_CHECK(next_start.snapshot().offer.way == oa::data::engine_feed::Way::none);

    const SignedFeed same = sign_text(feed_json(testing_release, built.package), "test-pin", 0x21);
    serve(server, same);
    update::Checker same_check(scratch.path);
    same_check.start(stable_source, built, false);
    OA_CHECK(wait_until(same_check, is_current, 5000));

    const SignedFeed newer =
        sign_text(feed_json(testing_release + 1, built.package), "test-pin", 0x21);
    serve(server, newer);
    update::Checker newer_check(scratch.path);
    newer_check.start(stable_source, built, false);
    OA_CHECK(wait_until(newer_check, is_offered, 5000));
    const update::CheckSnapshot shot = newer_check.snapshot();
    OA_CHECK(shot.offer.release != nullptr && shot.offer.release->release == testing_release + 1);
    OA_CHECK(!shot.asked);
}

/// An https feed whose TLS fails is read over http, with its signature still
/// checked. The local server speaks only http and hangs up on a handshake
/// after a moment.
void https_falls_back() {
    fixture::Server server;
    server.set_idle_close_ms(500);
    std::string listen_error;
    OA_CHECK(server.start(&listen_error));
    if (!listen_error.empty())
        return;
    const update::ThisBuild built = update::this_build({});
    const SignedFeed signed_feed =
        sign_text(feed_json(built.release + 1, built.package), "test-pin", 0x21);
    serve(server, signed_feed);
    update::Source source = test_source(server, signed_feed);
    source.feed_url.replace(0, std::string_view("http://").size(), "https://");
    source.test = false;
    {
        Scratch scratch("https-falls-back");
        update::Checker checker(scratch.path);
        checker.start(source, built, false);
        OA_CHECK(wait_until(checker, is_offered, 15000));
        OA_CHECK(checker.snapshot().checked_at.has_value());
        OA_CHECK(read_file(scratch.path / "feed.json") == signed_feed.bytes);
    }
    {
        update::Source forged = source;
        forged.keys[0].text = sign_text("{}", "test-pin", 0x55).key_text;
        Scratch scratch("https-forged");
        update::Checker checker(scratch.path);
        checker.start(forged, built, false);
        OA_CHECK(wait_until(checker, is_failed, 15000));
        OA_CHECK(checker.snapshot().failure_kind == update::CheckFailure::refused);
        std::error_code error;
        OA_CHECK(!fs::exists(scratch.path / "feed.json", error));
    }
    // A test feed keeps to its own address. Without TLS the client reads
    // https as http, so there is nothing to refuse.
    if (http::tls_available()) {
        source.test = true;
        Scratch scratch("https-test-feed");
        update::Checker checker(scratch.path);
        checker.start(source, built, false);
        OA_CHECK(wait_until(checker, is_failed, 15000));
        OA_CHECK(checker.snapshot().failure_kind == update::CheckFailure::connect);
    }
}

void missing_check(fixture::Server& server) {
    server.clear_log();
    Scratch scratch("missing");
    update::Checker checker(scratch.path);
    update::Source source;
    source.feed_url = server.url("/v1/engine/absent.json");
    source.test = true;
    checker.start(source, update::this_build({}), false);
    OA_CHECK(wait_until(checker, is_failed, 5000));
    const update::CheckSnapshot shot = checker.snapshot();
    OA_CHECK(shot.state == update::CheckState::failed);
    OA_CHECK(shot.failure == "the feed answered 404");
    OA_CHECK(shot.failure_kind == update::CheckFailure::connect);
    OA_CHECK(shot.checked_at.has_value());
    std::error_code error;
    OA_CHECK(!fs::exists(scratch.path / "feed.json", error));
}

void refused_check(fixture::Server& server) {
    const update::ThisBuild built = update::this_build({});
    const SignedFeed signed_feed =
        sign_text(feed_json(built.release + 1, built.package), "other-pin", 0x44);
    serve(server, signed_feed);
    Scratch scratch("refused");
    update::Checker checker(scratch.path);
    update::Source source = test_source(server, signed_feed);
    source.keys[0].id = "test-pin";
    source.keys[0].text = sign_text("{}", "test-pin", 0x21).key_text;
    checker.start(source, built, true);
    OA_CHECK(wait_until(checker, is_failed, 5000));
    const update::CheckSnapshot shot = checker.snapshot();
    OA_CHECK(shot.state == update::CheckState::failed);
    OA_CHECK(shot.failure == "unknown_key");
    OA_CHECK(shot.failure_kind == update::CheckFailure::refused);
    OA_CHECK(shot.checked_at.has_value());
    std::error_code error;
    OA_CHECK(!fs::exists(scratch.path / "feed.json", error));
    OA_CHECK(!fs::exists(scratch.path / "feed.json.sig", error));
}

void cancelled_check(fixture::Server& server) {
    const update::ThisBuild built = update::this_build({});
    const SignedFeed signed_feed =
        sign_text(feed_json(built.release + 1, built.package), "test-pin", 0x21);
    fixture::Reply delayed;
    delayed.status = 200;
    delayed.head_delay_ms = 30000;
    delayed.body = signed_feed.bytes;
    server.override_next("/v1/engine/held.json", delayed, 1);
    Scratch scratch("cancelled");
    update::Checker checker(scratch.path);
    update::Source source = test_source(server, signed_feed);
    source.feed_url = server.url("/v1/engine/held.json");
    checker.start(source, built, false);
    oa::base::threads::sleep_ms(200);
    checker.cancel();
    OA_CHECK(wait_until(checker, is_cancelled, 2000));
    const update::CheckSnapshot shot = checker.snapshot();
    OA_CHECK(shot.state == update::CheckState::cancelled);
    OA_CHECK(!shot.checked_at.has_value());
    std::error_code error;
    OA_CHECK(!fs::exists(scratch.path / "feed.json", error));
}

void timeout_check(fixture::Server& server) {
    fixture::Reply delayed;
    delayed.status = 200;
    delayed.head_delay_ms = 60000;
    delayed.body = {1, 2, 3};
    server.override_next("/v1/engine/slow.json", delayed, 1);
    Scratch scratch("timeout");
    update::Checker checker(scratch.path);
    update::Source source;
    source.feed_url = server.url("/v1/engine/slow.json");
    source.test = true;
    checker.start(source, update::this_build({}), false);
    OA_CHECK(wait_until(checker, is_failed, 25000));
    const update::CheckSnapshot shot = checker.snapshot();
    OA_CHECK(shot.state == update::CheckState::failed);
    OA_CHECK(shot.failure == http::failure_text(http::Failure::timed_out));
    OA_CHECK(shot.failure_kind == update::CheckFailure::connect);
    OA_CHECK(!shot.checked_at.has_value());
    std::error_code error;
    OA_CHECK(!fs::exists(scratch.path / "feed.json", error));
}

} // namespace

int main() {
    schedule();
    modes_round_trip();
    channels_and_addresses();
    pings_round_trip();
    fixture::Server server;
    server.set_idle_close_ms(120000);
    std::string listen_error;
    OA_CHECK(server.start(&listen_error));
    if (!listen_error.empty())
        return oa::test::check_exit_status();
    offered_check(server);
    current_check(server);
    a_stored_feed_is_remembered(server);
    testing_check(server);
    wrong_channel_checks(server);
    switching_back(server);
    https_falls_back();
    missing_check(server);
    refused_check(server);
    cancelled_check(server);
    timeout_check(server);
    return oa::test::check_exit_status();
}
