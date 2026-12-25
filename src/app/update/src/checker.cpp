// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The worker that fetches a feed and its signature, verifies them, and
// stores the verified bytes.
#include "oa/app/update/checker.hpp"

#include "oa/data/registry/trust.hpp"
#include "oa/netgame/http/client.hpp"
#include "oa/platform/files.hpp"

#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app::update {
namespace {

constexpr std::string_view https_scheme = "https://";

namespace http = oa::netgame::http;
namespace feed = oa::data::engine_feed;

/// One fetch: the client's outcome and the body it kept.
struct Fetched {
    http::Response response;
    std::vector<uint8_t> body;
};

/// Seconds since 1970.
///
/// @return the wall clock, as seconds
[[nodiscard]] int64_t wall_seconds() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::seconds>(now).count();
}

/// Fetches one address. The client sends its own user agent, and an https
/// fetch names no language, because the system's own HTTPS may otherwise send
/// the player's.
///
/// @param client the worker's client
/// @param url the address
/// @param cancel set when the check should stop
/// @return the outcome and the body
[[nodiscard]] Fetched
fetch_url(http::Client& client, const std::string& url, const std::atomic<bool>& cancel) {
    http::Request request;
    request.url = url;
    request.timeouts.connect_ms = 10000;
    request.timeouts.idle_ms = 15000;
    request.timeouts.total_ms = 30000;
    request.limits.max_body_bytes = feed::max_feed_bytes;
    request.cancel = &cancel;
    if (url.starts_with(https_scheme))
        request.headers.push_back({"Accept-Language", "*"});
    Fetched fetched;
    fetched.response = client.fetch(request, fetched.body);
    return fetched;
}

/// True when a whole 200 response was read.
///
/// @param response the outcome
/// @return true when the body is the resource
[[nodiscard]] bool accepted_response(const http::Response& response) noexcept {
    return response.failure == http::Failure::none && response.status == 200;
}

/// The http address to ask when an https one brought no answer.
///
/// An old system may have TLS the server no longer speaks, certificates that
/// have run out, or a wrong clock, and still has to be offered updates. The
/// feed's signature is what makes it genuine on either address. A test feed
/// is read at its own address only.
///
/// @param source the feed
/// @param response the outcome of the https fetch
/// @return the same address as http, or empty when it should not be asked
[[nodiscard]] std::string plain_address(const Source& source, const http::Response& response) {
    if (source.test || response.status != 0 || response.failure == http::Failure::cancelled)
        return {};
    // Without TLS the client has already asked over http.
    if (!source.feed_url.starts_with(https_scheme) || !http::tls_available())
        return {};
    return "http://" + source.feed_url.substr(https_scheme.size());
}

/// The line for a fetch that was not a 200.
///
/// @param which `the feed` or `the signature`
/// @param response the outcome
/// @return a short English line
[[nodiscard]] std::string http_failure(std::string_view which, const http::Response& response) {
    if (response.status != 0 && response.status != 200)
        return std::string(which) + " answered " + std::to_string(response.status);
    if (response.failure != http::Failure::none)
        return http::failure_text(response.failure);
    return std::string(which) + " was not read";
}

/// The pinned keys a source names. Empty means the engine's own.
///
/// @param source the feed and its keys
/// @return the keys as the feed check takes them
[[nodiscard]] std::vector<oa::data::registry::PinnedKey> pins_of(const Source& source) {
    std::vector<oa::data::registry::PinnedKey> pins;
    pins.reserve(source.keys.size());
    for (const FeedKey& key : source.keys) {
        oa::data::registry::PinnedKey pin;
        pin.registry = "test";
        pin.key_id = key.id;
        pin.public_key = key.text;
        pins.push_back(pin);
    }
    return pins;
}

/// Reads a whole file of at most the feed's limit. Empty when it cannot be read.
///
/// @param path the file
/// @return its bytes
[[nodiscard]] std::vector<uint8_t> read_small_file(const std::filesystem::path& path) {
    std::error_code error;
    const uintmax_t size = std::filesystem::file_size(path, error);
    if (error || size == 0 || size > feed::max_feed_bytes)
        return {};
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return {};
    std::vector<uint8_t> bytes(static_cast<std::size_t>(size));
    input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!input)
        return {};
    return bytes;
}

/// True when the response shows the server answered.
///
/// @param response the outcome
/// @return true when an HTTP status was read
[[nodiscard]] bool server_answered(const http::Response& response) noexcept {
    return response.status != 0;
}

} // namespace

Checker::Checker(std::filesystem::path updates_folder) : folder_(std::move(updates_folder)) {
}

Checker::~Checker() {
    {
        base::threads::LockGuard guard(mutex_);
        stop_ = true;
        cancel_.store(true);
    }
    wake_.notify_all();
    base::threads::join_thread(thread_);
}

void Checker::start(const Source& source, const ThisBuild& build, bool asked) {
    Job next_job;
    next_job.source = source;
    next_job.build = build;
    next_job.asked = asked;
    base::threads::LockGuard guard(mutex_);
    if (busy_ || stop_)
        return;
    cancel_.store(false);
    job_ = std::move(next_job);
    has_job_ = true;
    busy_ = true;
    CheckSnapshot checking;
    checking.state = CheckState::checking;
    checking.generation = snapshot_.generation + 1;
    snapshot_ = std::move(checking);
    if (!thread_started_) {
        if (!base::threads::start_thread(thread_, &Checker::thread_main, this)) {
            has_job_ = false;
            busy_ = false;
            CheckSnapshot failed;
            failed.state = CheckState::failed;
            failed.failure = "the check could not start";
            failed.failure_kind = CheckFailure::storage;
            failed.generation = snapshot_.generation + 1;
            snapshot_ = std::move(failed);
            return;
        }
        thread_started_ = true;
    }
    wake_.notify_one();
}

bool Checker::remember(const Source& source, const ThisBuild& build) {
    {
        base::threads::LockGuard guard(mutex_);
        if (busy_ || stop_ || snapshot_.state != CheckState::idle)
            return false;
    }
    feed::CheckRequest request;
    const std::vector<uint8_t> feed_bytes = read_small_file(folder_ / "feed.json");
    const std::vector<uint8_t> signature = read_small_file(folder_ / "feed.json.sig");
    if (feed_bytes.empty() || signature.empty())
        return false;
    const std::vector<oa::data::registry::PinnedKey> pins = pins_of(source);
    request.feed = feed_bytes;
    request.signature = signature;
    request.channel = channel_name(source.channel);
    if (!pins.empty())
        request.keys = pins;
    const feed::Checked checked = feed::check_feed(request);
    if (!checked.usable() || !checked.feed)
        return false;
    feed::Build asking;
    asking.version = build.version;
    asking.release = build.release;
    asking.package = build.package;
    CheckSnapshot known;
    known.feed = checked.feed;
    known.offer = feed::choose(*checked.feed, asking);
    known.state = known.offer.way == feed::Way::none ? CheckState::up_to_date : CheckState::offered;
    known.remembered = true;
    base::threads::LockGuard guard(mutex_);
    if (busy_ || stop_ || snapshot_.state != CheckState::idle)
        return false;
    known.generation = snapshot_.generation + 1;
    snapshot_ = std::move(known);
    return true;
}

void Checker::cancel() noexcept {
    cancel_.store(true);
}

CheckSnapshot Checker::snapshot() const {
    base::threads::LockGuard guard(mutex_);
    return snapshot_;
}

void Checker::thread_main(void* argument) {
    static_cast<Checker*>(argument)->run();
}

void Checker::run() {
    http::Client client;
    for (;;) {
        Job job;
        {
            base::threads::LockGuard guard(mutex_);
            while (!stop_ && !has_job_)
                wake_.wait(mutex_);
            if (stop_)
                return;
            job = std::move(job_);
            has_job_ = false;
        }
        if (cancel_.load()) {
            publish_cancelled();
            continue;
        }
        try {
            run_job(client, job);
        } catch (const std::exception& failure) {
            publish_failed(CheckFailure::storage, failure.what(), std::nullopt);
        } catch (...) {
            publish_failed(CheckFailure::storage, "the check failed", std::nullopt);
        }
    }
}

void Checker::run_job(http::Client& client, const Job& job) {
    if (cancel_.load()) {
        publish_cancelled();
        return;
    }
    std::string address = job.source.feed_url;
    Fetched feed_bytes = fetch_url(client, address, cancel_);
    if (std::string plain = plain_address(job.source, feed_bytes.response);
        !plain.empty() && !cancel_.load()) {
        address = std::move(plain);
        feed_bytes = fetch_url(client, address, cancel_);
    }
    std::optional<int64_t> reached;
    if (server_answered(feed_bytes.response))
        reached = wall_seconds();
    if (cancel_.load() || feed_bytes.response.failure == http::Failure::cancelled) {
        publish_cancelled();
        return;
    }
    if (!accepted_response(feed_bytes.response)) {
        publish_failed(
            CheckFailure::connect, http_failure("the feed", feed_bytes.response), reached
        );
        return;
    }

    const Fetched signature = fetch_url(client, address + ".sig", cancel_);
    if (server_answered(signature.response))
        reached = wall_seconds();
    if (cancel_.load() || signature.response.failure == http::Failure::cancelled) {
        publish_cancelled();
        return;
    }
    if (!accepted_response(signature.response)) {
        publish_failed(
            CheckFailure::connect, http_failure("the signature", signature.response), reached
        );
        return;
    }

    const std::vector<oa::data::registry::PinnedKey> pins = pins_of(job.source);
    feed::CheckRequest request;
    request.feed = feed_bytes.body;
    request.signature = signature.body;
    request.channel = channel_name(job.source.channel);
    if (!pins.empty())
        request.keys = pins;
    const feed::Checked checked = feed::check_feed(request);
    if (cancel_.load()) {
        publish_cancelled();
        return;
    }
    if (!checked.usable() || !checked.feed) {
        const char* const verdict = feed::verdict_text(checked.verdict);
        publish_failed(
            CheckFailure::refused, verdict != nullptr ? verdict : "the feed was refused", reached
        );
        return;
    }

    std::string stored;
    const bool feed_stored =
        oa::platform::replace_file(folder_ / "feed.json", feed_bytes.body, &stored);
    if (feed_stored)
        stored.clear();
    const bool signature_stored =
        feed_stored &&
        oa::platform::replace_file(folder_ / "feed.json.sig", signature.body, &stored);
    if (cancel_.load()) {
        publish_cancelled();
        return;
    }
    if (!feed_stored || !signature_stored) {
        if (stored.empty())
            stored = "the verified feed could not be stored";
        publish_failed(CheckFailure::storage, std::move(stored), reached);
        return;
    }

    feed::Build asking;
    asking.version = job.build.version;
    asking.release = job.build.release;
    asking.package = job.build.package;
    CheckSnapshot done;
    done.feed = checked.feed;
    done.offer = feed::choose(*checked.feed, asking);
    done.checked_at = reached;
    done.asked = job.asked;
    if (done.offer.way == feed::Way::none)
        done.state = CheckState::up_to_date;
    else
        done.state = CheckState::offered;
    publish_done(std::move(done));
}

void Checker::publish_failed(
    CheckFailure kind, std::string failure, std::optional<int64_t> checked
) {
    base::threads::LockGuard guard(mutex_);
    CheckSnapshot next;
    if (cancel_.load() || stop_) {
        next.state = CheckState::cancelled;
    } else {
        next.state = CheckState::failed;
        next.failure_kind = kind;
        next.failure = std::move(failure);
        next.checked_at = checked;
    }
    next.generation = snapshot_.generation + 1;
    snapshot_ = std::move(next);
    busy_ = false;
}

void Checker::publish_cancelled() {
    base::threads::LockGuard guard(mutex_);
    CheckSnapshot next;
    next.state = CheckState::cancelled;
    next.generation = snapshot_.generation + 1;
    snapshot_ = std::move(next);
    busy_ = false;
}

void Checker::publish_done(CheckSnapshot next) {
    base::threads::LockGuard guard(mutex_);
    if (cancel_.load() || stop_) {
        next = CheckSnapshot{};
        next.state = CheckState::cancelled;
    }
    next.generation = snapshot_.generation + 1;
    snapshot_ = std::move(next);
    busy_ = false;
}

} // namespace oa::app::update
