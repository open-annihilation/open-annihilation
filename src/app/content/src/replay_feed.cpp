// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Core Prime's replay list in the running game. One worker reads the JSON
// feed. Another downloads one recording at a time, so a file that is waiting
// does not hold the list or a card. The main thread publishes the pages.
// A list the player is looking at stays as it is; it is read again when they
// show it once more. A saved file is watched once its needs have been offered.
// The game never downloads a .tad.

#include "oa/app/content/replay_feed.hpp"
#include "oa/app/content/download_api.hpp"
#include "oa/app/content/downloads.hpp"
#include "oa/base/sha256.hpp"
#include "oa/base/text.hpp"
#include "oa/base/threads.hpp"
#include "oa/data/replays/feed.hpp"
#include "oa/data/replays/interface_words.hpp"
#include "oa/data/replays/replays.hpp"
#include "oa/formats/url.hpp"
#include "oa/netgame/http/client.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/replays.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/replay_shelf/replay_shelf.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::app::content {

using ReplayGame = oa::data::replays::ReplayGame;
namespace fs = std::filesystem;
namespace http = oa::netgame::http;
namespace library = oa::ui::library;
namespace platform = oa::platform;
namespace replay_data = oa::data::replays;
namespace replay_shelf = oa::ui::replay_shelf;
namespace sha256 = oa::base::sha256;
namespace url = oa::formats::url;

namespace {

constexpr std::string_view kLogPrefix = "open-annihilation: library: ";
constexpr std::string_view kKnownDownloadApi = "http://downloads.coreprime.net/api/v1";
constexpr std::string_view kCorePrimeId = "coreprime";
constexpr std::string_view kKingdomsDownloadApi = "https://downloads.coreprime.net/api/v1";
constexpr std::string_view kReleaseMismatch = "release_mismatch";
constexpr std::string_view kUnknownPackage = "unknown_package";
constexpr std::string_view kUnknownReplay = "unknown_replay";
constexpr std::string_view kReplaysUnavailable = "replays_unavailable";
constexpr uint32_t kBackoffMinMs = 5000;
constexpr uint32_t kBackoffMaxMs = 60000;
constexpr uint32_t kBackoffHardMs = 60000;
/// The same bounds the package downloads use (download.cpp).
constexpr uint32_t kRateReasks = 3;
constexpr uint32_t kPollLimit = 1000;
constexpr uint32_t kRetryAfterDefaultSeconds = 30;
constexpr uint32_t kRetryAfterCapSeconds = 300;
constexpr uint32_t kWaitSliceMs = 50;
/// A guard, not a product limit: the id plus a count names a file after the
/// map and its time are already on disk.
constexpr uint32_t kNameGuard = 100000;
constexpr int32_t kTmYearBase = 1900;
constexpr uint64_t kFeedBodyBytes = 2ULL * 1024ULL * 1024ULL;

void core_log(std::string_view line) {
    std::cerr << kLogPrefix << line << '\n';
}

std::string strip_slash(std::string text) {
    while (!text.empty() && text.back() == '/')
        text.pop_back();
    return text;
}

std::optional<sha256::Digest> digest_of_file(const fs::path& file) {
    std::error_code error;
    const auto size = fs::file_size(file, error);
    if (error || size > replay_data::most_file_bytes)
        return std::nullopt;
    std::ifstream input(file, std::ios::binary);
    if (!input)
        return std::nullopt;
    // A recording may already be on disk. Check it without holding a second copy.
    std::array<uint8_t, 16384> chunk;
    sha256::Hasher hasher;
    auto left = size;
    while (left != 0) {
        const auto count = static_cast<std::size_t>(std::min<uintmax_t>(left, chunk.size()));
        if (!input.read(reinterpret_cast<char*>(chunk.data()), static_cast<std::streamsize>(count)))
            return std::nullopt;
        sha256::update(hasher, std::span{chunk}.first(count));
        left -= count;
    }
    return sha256::finish(hasher);
}

bool write_bytes(const fs::path& file, const std::vector<uint8_t>& bytes) {
    std::error_code made;
    fs::create_directories(file.parent_path(), made);
    if (made)
        return false;
    std::ofstream output(file, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    output.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
    return static_cast<bool>(output);
}

void remove_file(const fs::path& file) {
    std::error_code failed;
    fs::remove(file, failed);
}

/// `YYYY-MM-DD HHMM` in UTC, so two replays of one map can each have a file.
std::string recorded_stamp(int64_t seconds) {
    if (seconds <= 0)
        return {};
    const auto instant = static_cast<std::time_t>(seconds);
    std::tm parts{};
#if defined(_WIN32)
    if (gmtime_s(&parts, &instant) != 0)
        return {};
#else
    if (gmtime_r(&instant, &parts) == nullptr)
        return {};
#endif
    char buffer[32];
    std::snprintf(
        buffer,
        sizeof(buffer),
        "%04d-%02d-%02d %02d%02d",
        parts.tm_year + kTmYearBase,
        parts.tm_mon + 1,
        parts.tm_mday,
        parts.tm_hour,
        parts.tm_min
    );
    return buffer;
}

std::string feed_origin_of(const ReplayAccess& source) {
    const std::string& configured = source.origin;
    if (configured.empty())
        return std::string(replay_data::core_prime_feed_origin);
    return strip_slash(configured);
}

std::optional<url::Url> download_api_of(const ReplayAccess& source) {
    const std::string& configured = source.origin;
    if (!configured.empty())
        return url::parse_http_url(strip_slash(configured) + "/api/v1");
    if (const std::shared_ptr<const content::Snapshot> snapshot = source.snapshot()) {
        for (const content::RegistryView& registry : snapshot->registries) {
            if (registry.registry.descriptor.id == kCorePrimeId && registry.registry.descriptor.api)
                return *registry.registry.descriptor.api;
        }
    }
    return url::parse_http_url(
        source.game == ReplayGame::kingdoms ? kKingdomsDownloadApi : kKnownDownloadApi
    );
}

std::string query_key_of(const library::Library& model, std::string_view handle) {
    using library::CorePrimeFilter;
    const CorePrimeFilter filter = model.replays.core_filter;
    if (filter == CorePrimeFilter::longest)
        return "longest";
    if (filter == CorePrimeFilter::downloads)
        return "downloads";
    if (filter == CorePrimeFilter::planet && !model.replays.planet.empty())
        return "newest\n" + model.replays.planet;
    if (filter == CorePrimeFilter::mine && !handle.empty())
        return "newest\nplayer=" + std::string(handle);
    return "newest";
}

replay_data::FeedQuery query_from_key(std::string_view key, std::string_view after) {
    replay_data::FeedQuery query;
    query.first = replay_data::replay_page_size;
    const std::size_t split = key.find('\n');
    if (split == std::string_view::npos) {
        query.sort = std::string(key);
    } else {
        query.sort = std::string(key.substr(0, split));
        const std::string_view rest = key.substr(split + 1);
        constexpr std::string_view player = "player=";
        if (rest.starts_with(player))
            query.player = std::string(rest.substr(player.size()));
        else
            query.planet = std::string(rest);
    }
    query.after = std::string(after);
    return query;
}

std::string body_text(const std::vector<uint8_t>& body) {
    return std::string(reinterpret_cast<const char*>(body.data()), body.size());
}

http::Response fetch_get(
    http::Client& client,
    const std::string& address,
    std::vector<uint8_t>& body,
    uint64_t limit,
    const std::atomic<bool>* cancel
) {
    http::Request request;
    request.method = http::Method::get;
    request.url = address;
    request.cancel = cancel;
    request.limits.max_body_bytes = limit;
    request.timeouts.total_ms = 120000;
    return client.fetch(request, body);
}

} // namespace

/// One page of one query, and one replay's file coming down on its own worker.
struct CorePrimeShelf {
    enum class AskKind : uint8_t { list, entry, file, locate, battle };
    enum class FileHow : uint8_t {
        saved,
        already,
        mismatch,
        removed,
        unavailable,
        offline,
        failed
    };

    /// Which sentence a finished download shows. The main thread looks it up.
    enum class FileNotice : uint8_t {
        none,
        offline,
        unavailable,
        mismatch,
        no_file,
        not_saved,
        browser,
        expired,
        server
    };

    struct Ask {
        ReplayGame game{};
        uint64_t size{};
        bool (*recognised)(std::span<const uint8_t>){};

        AskKind kind{AskKind::list};
        std::string key{};
        std::string after{};
        std::string id{};
        bool watch{};
        int64_t revision{};
        std::string sha{};
        std::string title{};
        int64_t recorded{};
        std::string origin{};
        url::Url api{};
        bool have_api{};
        fs::path recordings{};
        std::string language{};
        std::optional<std::string> install{};
        /// The file generation this ask was queued at. A newer one cancels it.
        uint64_t generation{};
        /// A battle lookup's player, kind and game id. The kind is a registered id.
        std::string player{};
        std::string kind_id{};
        std::string game_id{};
        /// Put the entry into the list on screen when no page holds it yet.
        bool insert{};
    };

    struct Done {
        AskKind kind{AskKind::list};
        std::string key{};
        std::string after{};
        bool network{};
        int http_status{};
        uint32_t retry_after_seconds{};
        replay_data::FeedStatus status{replay_data::FeedStatus::unreadable};
        replay_data::FeedPage page{};
        replay_data::FeedEntry entry{};
        bool have_entry{};
        replay_data::FeedFailure failure{};
        FileHow how{FileHow::failed};
        FileNotice notice{FileNotice::none};
        std::string message{};
        std::string id{};
        bool watch{};
        std::string relative{};
        /// The worker stopped because the shelf was closed. Say nothing.
        bool quiet{};
        /// Copied from the ask: show this entry even when no page held it.
        bool insert{};
        std::string game_id{};
    };

    struct Cache {
        std::string key{};
        std::vector<replay_data::FeedEntry> items{};
        int64_t total{};
        std::string next{};
        uint32_t fetched_ms{};
        bool have{};
        bool loading{};
        bool next_loading{};
        bool offline{};
        bool unreadable{};
        bool unavailable{};
        uint32_t failed_ms{};
        bool failed{};
        /// The wait the next failure uses, doubling from 5 seconds to 60.
        uint32_t wait_ms{kBackoffMinMs};
        /// How long the failure now in `failed` waits before another ask.
        uint32_t delay_ms{kBackoffMinMs};
        /// Page 1 may replace the rows. Set when this list is shown again.
        bool refresh{true};
    };

    struct Gaps {
        std::string id{};
        uint64_t generation{};
        /// R19's install stamp. A kept release or an update changes the card.
        std::string install{};
        std::vector<replay_data::ContentGap> gaps{};
    };

    base::threads::Mutex mutex{};
    base::threads::ConditionVariable wake{};
    base::threads::Thread thread{};
    base::threads::ConditionVariable file_wake{};
    base::threads::Thread file_thread{};
    std::atomic<bool> cancel{false};
    /// Bumped to stop the file that is waiting. Queued files take the new value.
    std::atomic<uint64_t> file_generation{1};
    /// Which of `file_cancel_flag` the file now in flight watches. Flipped per fetch.
    std::atomic<uint32_t> file_slot{0};
    /// One flag per fetch. Closing sets both, so a new fetch cannot clear a close.
    std::array<std::atomic<bool>, 2> file_cancel_flag{};
    bool stop{};
    bool started{};
    bool file_started{};
    std::vector<Ask> waiting{};
    std::vector<Ask> file_waiting{};
    std::vector<Done> done{};
    /// The file the file worker has taken. Empty when it is between files.
    std::string file_running_id{};
    bool file_running{};

    // No Share until a list has identified the game. An older service
    // silently returns the other game's public list.
    bool confirmed{};
    bool unsupported{};
    std::vector<Cache> caches{};
    std::string shown_key{};
    std::string downloading_id{};
    bool watch_when_saved{};
    std::string watch_after{};
    std::string watch_relative{};
    std::string detail_id{};
    std::string detail_failed{};
    uint32_t detail_failed_ms{};
    uint32_t detail_wait_ms{kBackoffMinMs};
    uint32_t detail_delay_ms{kBackoffMinMs};
    std::optional<Gaps> gaps{};
    bool worker_failed{};
    /// Planets named by any page loaded this run, in the order they were seen.
    std::vector<std::string> planets{};

    /// A file saved this run, so the card can say so before the folder is read.
    struct SavedHere {
        std::string id{};
        std::string relative{};
    };

    std::vector<SavedHere> saved{};
    /// A chosen replay whose file is not under Recordings/Core Prime.
    std::vector<std::string> locate_missed{};
    /// The replay whose file the list worker is looking for.
    std::string locate_id{};
    /// The Core Prime tab was showing on the previous pump.
    bool was_wanted{};
    bool was_online{}; ///< the previous frame showed the service's list
    /// The downloading replay is waiting on a check or a 429.
    bool download_waiting{};

    /// What the card says while a check or a 429 is still in progress.
    struct LiveNote {
        enum class Kind : uint8_t { none, challenge, rate };
        Kind kind{Kind::none};
        std::string id{};
        std::string code{};
        std::string address{};
        uint32_t seconds{};
    };

    LiveNote note{};
    /// The note the main thread last wrote onto the card.
    std::string noted_id{};
    std::string noted_sentence{};

    /// Whether the selected battle on this computer is listed.
    struct Battle {
        bool active{};
        std::string path{};
        std::string key{};
        std::string player{};
        std::string kind_id{};
        std::string game_id{};
        std::string id{};
        library::CoreListing listing{library::CoreListing::unknown};
        bool loading{};
        bool failed{};
        uint32_t failed_ms{};
        uint32_t wait_ms{kBackoffMinMs};
        uint32_t delay_ms{kBackoffMinMs};
    };

    Battle battle{};
    /// An entry fetched by id, kept until the list on screen can show it.
    std::optional<replay_data::FeedEntry> insert_entry{};
    std::string select_after{};
};

namespace {

CorePrimeShelf::Cache* cache_for(CorePrimeShelf& shelf, std::string_view key) {
    for (CorePrimeShelf::Cache& cache : shelf.caches)
        if (cache.key == key)
            return &cache;
    return nullptr;
}

const CorePrimeShelf::Cache* cache_for(const CorePrimeShelf& shelf, std::string_view key) {
    for (const CorePrimeShelf::Cache& cache : shelf.caches)
        if (cache.key == key)
            return &cache;
    return nullptr;
}

CorePrimeShelf::Cache& ensure_cache(CorePrimeShelf& shelf, const std::string& key) {
    if (CorePrimeShelf::Cache* found = cache_for(shelf, key))
        return *found;
    CorePrimeShelf::Cache cache;
    cache.key = key;
    shelf.caches.push_back(std::move(cache));
    return shelf.caches.back();
}

std::optional<replay_data::FeedEntry> entry_copy(const CorePrimeShelf& shelf, std::string_view id) {
    std::optional<replay_data::FeedEntry> found;
    const CorePrimeShelf::Cache* shown = cache_for(shelf, shelf.shown_key);
    const auto take = [&](const CorePrimeShelf::Cache& cache) {
        for (const replay_data::FeedEntry& entry : cache.items) {
            if (entry.id == id)
                found = entry;
        }
    };
    if (shown != nullptr)
        take(*shown);
    if (!found) {
        for (const CorePrimeShelf::Cache& cache : shelf.caches)
            take(cache);
    }
    return found;
}

void keep_needs(replay_data::FeedEntry& incoming, const replay_data::FeedEntry& held) {
    if (incoming.needs_present || !held.needs_present)
        return;
    incoming.needs_present = true;
    incoming.replay.needs = held.replay.needs;
    incoming.replay.needs_read = held.replay.needs_read;
}

void merge_items(
    std::vector<replay_data::FeedEntry>& held,
    std::vector<replay_data::FeedEntry> incoming,
    bool replace
) {
    if (replace) {
        const std::vector<replay_data::FeedEntry> previous = std::move(held);
        held.clear();
        held.reserve(incoming.size());
        for (replay_data::FeedEntry& entry : incoming) {
            for (const replay_data::FeedEntry& old : previous) {
                if (old.id == entry.id) {
                    keep_needs(entry, old);
                    break;
                }
            }
            held.push_back(std::move(entry));
        }
        return;
    }
    for (replay_data::FeedEntry& entry : incoming) {
        bool found = false;
        for (replay_data::FeedEntry& kept : held) {
            if (kept.id != entry.id)
                continue;
            keep_needs(entry, kept);
            kept = std::move(entry);
            found = true;
            break;
        }
        if (!found)
            held.push_back(std::move(entry));
    }
}

void store_entry(CorePrimeShelf& shelf, const replay_data::FeedEntry& entry) {
    for (CorePrimeShelf::Cache& cache : shelf.caches) {
        for (replay_data::FeedEntry& held : cache.items) {
            if (held.id == entry.id)
                held = entry;
        }
    }
}

void drop_entry(CorePrimeShelf& shelf, std::string_view id) {
    for (CorePrimeShelf::Cache& cache : shelf.caches) {
        std::vector<replay_data::FeedEntry> kept;
        kept.reserve(cache.items.size());
        for (replay_data::FeedEntry& entry : cache.items) {
            if (entry.id != id)
                kept.push_back(std::move(entry));
        }
        cache.items = std::move(kept);
    }
    if (shelf.insert_entry && shelf.insert_entry->id == id)
        shelf.insert_entry.reset();
}

bool queued(const CorePrimeShelf& shelf, const CorePrimeShelf::Ask& ask) {
    for (const CorePrimeShelf::Ask& held : shelf.waiting) {
        if (held.kind == ask.kind && held.key == ask.key && held.after == ask.after &&
            held.id == ask.id)
            return true;
    }
    return false;
}

bool post_ask(CorePrimeShelf& shelf, CorePrimeShelf::Ask ask) {
    const bool file = ask.kind == CorePrimeShelf::AskKind::file;
    {
        base::threads::LockGuard held(shelf.mutex);
        if (shelf.stop)
            return false;
        if (file) {
            if (shelf.file_running_id == ask.id)
                return false;
            for (const CorePrimeShelf::Ask& held_ask : shelf.file_waiting) {
                if (held_ask.id == ask.id)
                    return false;
            }
            shelf.file_waiting.push_back(std::move(ask));
        } else {
            // A new battle lookup replaces ones still waiting. The player
            // moved to another row; an answer for a row they left is dropped
            // before it is sent. One already in flight still finishes, and
            // its answer is kept only when it is still the selected battle.
            if (ask.kind == CorePrimeShelf::AskKind::battle) {
                std::vector<CorePrimeShelf::Ask> kept;
                kept.reserve(shelf.waiting.size());
                for (CorePrimeShelf::Ask& held_ask : shelf.waiting) {
                    if (held_ask.kind != CorePrimeShelf::AskKind::battle)
                        kept.push_back(std::move(held_ask));
                }
                shelf.waiting = std::move(kept);
            }
            if (queued(shelf, ask))
                return false;
            shelf.waiting.push_back(std::move(ask));
        }
    }
    if (file)
        shelf.file_wake.notify_all();
    else
        shelf.wake.notify_all();
    return true;
}

bool may_retry(const CorePrimeShelf::Cache& cache, uint32_t now) {
    return !cache.failed || now - cache.failed_ms >= cache.delay_ms;
}

struct Backoff {
    uint32_t delay_ms{kBackoffMinMs};
    uint32_t next_wait_ms{kBackoffMinMs};
};

/// The wait a failed list or detail uses. A 503 or a 429 waits at least a
/// minute, or its Retry-After when that is longer. Anything else waits at
/// least 5 seconds and doubles up to a minute.
Backoff backoff_for(uint32_t wait_ms, int http_status, uint32_t retry_after, bool unavailable) {
    const bool hard = http_status == 503 || http_status == 429 || unavailable;
    uint32_t delay = wait_ms < kBackoffMinMs ? kBackoffMinMs : wait_ms;
    if (hard) {
        delay = kBackoffHardMs;
        const uint64_t named = static_cast<uint64_t>(retry_after) * 1000ULL;
        if (named > delay)
            delay = static_cast<uint32_t>(std::min<uint64_t>(named, 300000ULL));
    }
    Backoff out;
    out.delay_ms = delay;
    out.next_wait_ms = hard ? kBackoffMinMs : std::min(kBackoffMaxMs, delay * 2);
    return out;
}

/// Reads a feed response and retains the server's retry time for the page or card.
void fetch_feed(
    http::Client& client,
    const std::string& address,
    const std::atomic<bool>* cancel,
    CorePrimeShelf::Done& done,
    std::vector<uint8_t>& body
) {
    const http::Response response = fetch_get(client, address, body, kFeedBodyBytes, cancel);
    done.network = response.failure != http::Failure::none || response.status == 0;
    const content::ApiError error =
        content::read_api_error(response.status, body, response.header("retry-after"));
    done.http_status = response.status;
    done.retry_after_seconds = error.retry_after_seconds;
}

std::string list_sentence(const library::Library& model, std::string_view word) {
    return std::string(library::shown(model.text, word));
}

void fill_request(content::KeyRequest& request, const CorePrimeShelf::Ask& ask) {
    request.kind = oa::data::catalogue::Kind::oamod;
    request.kind_text = ask.game == ReplayGame::kingdoms ? "tkd" : "oademo";
    request.package = ask.id;
    request.release = ask.revision;
    request.engine = std::string(content::engine_version());
    request.platform = std::string(content::platform_name());
    request.arch = std::string(content::arch_name());
    request.language = ask.language.empty() ? std::string("en") : ask.language;
    request.reason = content::DownloadReason::install;
    request.install = ask.install;
}

void post_key_result(
    http::Client& client,
    const url::Url& api,
    std::string_view download,
    content::KeyResult result,
    uint64_t bytes,
    int64_t began,
    const std::atomic<bool>* cancel
) {
    if (cancel != nullptr && cancel->load())
        return;
    const int64_t seconds = std::max<int64_t>(0, static_cast<int64_t>(std::time(nullptr)) - began);
    std::string why;
    if (!content::post_result(client, api, download, result, bytes, seconds, &why) && !why.empty())
        core_log("the replay's result was not accepted: " + why);
}

CorePrimeShelf::Done
fetch_list(http::Client& client, const CorePrimeShelf::Ask& ask, const std::atomic<bool>* cancel) {
    CorePrimeShelf::Done done;
    done.kind = CorePrimeShelf::AskKind::list;
    done.key = ask.key;
    done.after = ask.after;
    std::vector<uint8_t> body;
    fetch_feed(
        client,
        replay_data::feed_list_url(ask.origin, query_from_key(ask.key, ask.after), ask.game),
        cancel,
        done,
        body
    );
    if (done.network)
        return done;
    if (done.http_status == 503 || done.http_status == 429) {
        const replay_data::FeedPageResult page =
            replay_data::parse_replay_page(body_text(body), ask.game);
        done.status = replay_data::FeedStatus::error;
        if (page.status == replay_data::FeedStatus::error)
            done.failure = page.failure;
        else if (done.http_status == 503)
            done.failure.error = std::string(kReplaysUnavailable);
        return done;
    }
    const replay_data::FeedPageResult page =
        replay_data::parse_replay_page(body_text(body), ask.game);
    done.status = page.status;
    done.page = page.page;
    done.failure = page.failure;
    return done;
}

CorePrimeShelf::Done fetch_battle(
    http::Client& client, const CorePrimeShelf::Ask& ask, const std::atomic<bool>* cancel
) {
    CorePrimeShelf::Done done;
    done.kind = CorePrimeShelf::AskKind::battle;
    done.key = ask.key;
    done.game_id = ask.game_id;
    replay_data::FeedQuery query;
    query.first = replay_data::replay_page_most;
    query.sort = "newest";
    query.kind = ask.kind_id;
    query.player = ask.player;
    std::vector<uint8_t> body;
    fetch_feed(client, replay_data::feed_list_url(ask.origin, query, ask.game), cancel, done, body);
    if (done.network)
        return done;
    const replay_data::FeedPageResult page =
        replay_data::parse_replay_page(body_text(body), ask.game);
    done.status = page.status;
    done.page = page.page;
    done.failure = page.failure;
    return done;
}

CorePrimeShelf::Done fetch_entry_done(
    http::Client& client, const CorePrimeShelf::Ask& ask, const std::atomic<bool>* cancel
) {
    CorePrimeShelf::Done done;
    done.kind = CorePrimeShelf::AskKind::entry;
    done.id = ask.id;
    done.watch = ask.watch;
    done.insert = ask.insert;
    const std::string address = replay_data::feed_entry_url(ask.origin, ask.id, ask.game);
    if (address.empty()) {
        done.status = replay_data::FeedStatus::refused;
        return done;
    }
    std::vector<uint8_t> body;
    fetch_feed(client, address, cancel, done, body);
    if (done.network)
        return done;
    if (done.http_status == 503 || done.http_status == 429) {
        const replay_data::FeedEntryResult entry =
            replay_data::parse_replay_entry(body_text(body), ask.game);
        done.status = replay_data::FeedStatus::error;
        if (entry.status == replay_data::FeedStatus::error)
            done.failure = entry.failure;
        else if (done.http_status == 503)
            done.failure.error = std::string(kReplaysUnavailable);
        return done;
    }
    const replay_data::FeedEntryResult entry =
        replay_data::parse_replay_entry(body_text(body), ask.game);
    if (entry.status == replay_data::FeedStatus::entry && entry.entry.id != ask.id) {
        done.status = replay_data::FeedStatus::refused;
        return done;
    }
    done.status = entry.status;
    done.entry = entry.entry;
    done.have_entry = entry.status == replay_data::FeedStatus::entry;
    done.failure = entry.failure;
    return done;
}

std::optional<replay_data::FeedEntry> read_entry_now(
    http::Client& client,
    const CorePrimeShelf::Ask& ask,
    const std::atomic<bool>* cancel,
    bool& network
) {
    network = false;
    const std::string address = replay_data::feed_entry_url(ask.origin, ask.id, ask.game);
    if (address.empty())
        return std::nullopt;
    std::vector<uint8_t> body;
    const http::Response response = fetch_get(client, address, body, kFeedBodyBytes, cancel);
    if (response.failure != http::Failure::none || response.status == 0) {
        network = true;
        return std::nullopt;
    }
    const replay_data::FeedEntryResult entry =
        replay_data::parse_replay_entry(body_text(body), ask.game);
    if (entry.status != replay_data::FeedStatus::entry || entry.entry.id != ask.id)
        return std::nullopt;
    return entry.entry;
}

struct PlacedFile {
    std::string relative{};
    fs::path file{};
    bool matches{};
};

/// A free path, or a file that is already the replay. A name that is taken by
/// other bytes, or that the folder will not hold, is skipped.
std::optional<PlacedFile> consider_name(
    const CorePrimeShelf::Ask& ask, const std::string& named, const sha256::Digest& expected
) {
    if (named.empty())
        return std::nullopt;
    const std::string relative = std::string(replay_data::core_prime_folder_name) + "/" + named +
                                 (ask.game == ReplayGame::kingdoms ? ".tkd" : ".oademo");
    const std::optional<fs::path> file = replay_shelf::replay_file(ask.recordings, relative);
    if (!file)
        return std::nullopt;
    std::error_code missing;
    const bool there = fs::exists(*file, missing);
    if (missing)
        return std::nullopt;
    if (!there) {
        PlacedFile placed;
        placed.relative = relative;
        placed.file = *file;
        return placed;
    }
    const std::optional<sha256::Digest> have = digest_of_file(*file);
    if (have && *have == expected) {
        PlacedFile placed;
        placed.relative = relative;
        placed.file = *file;
        placed.matches = true;
        return placed;
    }
    return std::nullopt;
}

/// The map's name, then that name with the recorded time, then the id, then
/// the id and a count. The count is a guard so a full folder still ends.
std::optional<PlacedFile> place_named(
    const CorePrimeShelf::Ask& ask, std::string_view title, const sha256::Digest& expected
) {
    const std::string stem = replay_data::recording_stem(title.empty() ? ask.id : title);
    const std::string stamp = recorded_stamp(ask.recorded);
    if (const std::optional<PlacedFile> placed = consider_name(ask, stem, expected))
        return placed;
    if (!stamp.empty()) {
        if (const std::optional<PlacedFile> placed =
                consider_name(ask, stem + " " + stamp, expected))
            return placed;
    }
    const std::string base = ask.id.empty() ? stem : ask.id;
    if (base != stem) {
        if (const std::optional<PlacedFile> placed = consider_name(ask, base, expected))
            return placed;
    }
    for (uint32_t copy = 2; copy <= kNameGuard; ++copy) {
        if (const std::optional<PlacedFile> placed =
                consider_name(ask, base + " " + std::to_string(copy), expected))
            return placed;
    }
    return std::nullopt;
}

/// The same names as `place_named`. The first name that is not on disk means
/// the replay was not saved: a download would have used that name. A file
/// whose digest matches is the saved replay.
enum class NameLook : uint8_t { next, missing, found };

NameLook look_saved_name(
    const CorePrimeShelf::Ask& ask,
    const std::string& named,
    const sha256::Digest& expected,
    std::string& relative
) {
    if (named.empty())
        return NameLook::next;
    const std::string path = std::string(replay_data::core_prime_folder_name) + "/" + named +
                             (ask.game == ReplayGame::kingdoms ? ".tkd" : ".oademo");
    const std::optional<fs::path> file = replay_shelf::replay_file(ask.recordings, path);
    if (!file)
        return NameLook::next;
    std::error_code missing;
    const bool there = fs::exists(*file, missing);
    if (missing)
        return NameLook::next;
    if (!there)
        return NameLook::missing;
    const std::optional<sha256::Digest> have = digest_of_file(*file);
    if (have && *have == expected) {
        relative = path;
        return NameLook::found;
    }
    return NameLook::next;
}

std::optional<std::string> locate_saved(
    const CorePrimeShelf::Ask& ask, std::string_view title, const sha256::Digest& expected
) {
    const std::string stem = replay_data::recording_stem(title.empty() ? ask.id : title);
    const std::string stamp = recorded_stamp(ask.recorded);
    std::string relative;
    const auto take = [&](const std::string& named) {
        return look_saved_name(ask, named, expected, relative);
    };
    NameLook look = take(stem);
    if (look == NameLook::found)
        return relative;
    if (look == NameLook::missing)
        return std::nullopt;
    if (!stamp.empty()) {
        look = take(stem + " " + stamp);
        if (look == NameLook::found)
            return relative;
        if (look == NameLook::missing)
            return std::nullopt;
    }
    const std::string base = ask.id.empty() ? stem : ask.id;
    if (base != stem) {
        look = take(base);
        if (look == NameLook::found)
            return relative;
        if (look == NameLook::missing)
            return std::nullopt;
    }
    for (uint32_t copy = 2; copy <= kNameGuard; ++copy) {
        look = take(base + " " + std::to_string(copy));
        if (look == NameLook::found)
            return relative;
        if (look == NameLook::missing)
            return std::nullopt;
    }
    return std::nullopt;
}

CorePrimeShelf::Done locate_file(const CorePrimeShelf::Ask& ask) {
    CorePrimeShelf::Done done;
    done.kind = CorePrimeShelf::AskKind::locate;
    done.id = ask.id;
    const std::optional<sha256::Digest> expected = sha256::parse_hex(ask.sha);
    if (!expected) {
        done.how = CorePrimeShelf::FileHow::failed;
        return done;
    }
    const std::string title = ask.title.empty() ? ask.id : ask.title;
    if (const std::optional<std::string> relative = locate_saved(ask, title, *expected)) {
        done.how = CorePrimeShelf::FileHow::already;
        done.relative = *relative;
    } else {
        done.how = CorePrimeShelf::FileHow::failed;
    }
    return done;
}

void set_live_note(CorePrimeShelf& shelf, CorePrimeShelf::LiveNote note) {
    base::threads::LockGuard held(shelf.mutex);
    shelf.note = std::move(note);
}

void clear_live_note(CorePrimeShelf& shelf) {
    base::threads::LockGuard held(shelf.mutex);
    shelf.note = {};
}

/// The shelf is closing, or this file's wait was cancelled.
bool stopped(const CorePrimeShelf& shelf, uint64_t generation, const std::atomic<bool>* cancel) {
    if (cancel != nullptr && cancel->load())
        return true;
    return shelf.file_generation.load() != generation;
}

/// Sleeps in short slices so Cancel, or closing the Library, can stop the wait.
bool wait_out(
    const CorePrimeShelf& shelf,
    uint64_t generation,
    const std::atomic<bool>* cancel,
    uint32_t milliseconds
) {
    uint32_t left = milliseconds;
    while (left > 0) {
        if (stopped(shelf, generation, cancel))
            return false;
        const uint32_t slice = left < kWaitSliceMs ? left : kWaitSliceMs;
        base::threads::sleep_ms(slice);
        left -= slice;
    }
    return !stopped(shelf, generation, cancel);
}

void quiet_stop(CorePrimeShelf& shelf, CorePrimeShelf::Done& done) {
    clear_live_note(shelf);
    done.quiet = true;
}

/// Writes the bytes beside the final name and renames them into place, so a
/// cut write never leaves a damaged recording under the name the player sees.
bool commit_bytes(const PlacedFile& placed, const std::vector<uint8_t>& body) {
    fs::path temporary = placed.file;
    temporary += ".part";
    if (!write_bytes(temporary, body)) {
        remove_file(temporary);
        return false;
    }
    std::error_code existing;
    if (fs::exists(placed.file, existing) || existing) {
        remove_file(temporary);
        return false;
    }
    std::error_code renamed;
    fs::rename(temporary, placed.file, renamed);
    if (renamed) {
        remove_file(temporary);
        return false;
    }
    return true;
}

CorePrimeShelf::Done fetch_file(
    http::Client& client,
    CorePrimeShelf& shelf,
    CorePrimeShelf::Ask ask,
    const std::atomic<bool>* cancel
) {
    CorePrimeShelf::Done done;
    done.kind = CorePrimeShelf::AskKind::file;
    done.id = ask.id;
    done.watch = ask.watch;
    const std::optional<sha256::Digest> expected = sha256::parse_hex(ask.sha);
    if (!expected || !ask.have_api) {
        done.how = CorePrimeShelf::FileHow::failed;
        done.notice = CorePrimeShelf::FileNotice::no_file;
        return done;
    }
    sha256::Digest file_digest = *expected;
    std::optional<PlacedFile> placed;
    // A release change can give the recording another name or digest.
    const auto needs_download = [&] {
        placed = place_named(ask, ask.title.empty() ? ask.id : ask.title, file_digest);
        if (!placed) {
            done.how = CorePrimeShelf::FileHow::failed;
            done.notice = CorePrimeShelf::FileNotice::not_saved;
            return false;
        }
        if (!placed->matches)
            return true;
        done.how = CorePrimeShelf::FileHow::already;
        done.relative = placed->relative;
        return false;
    };
    if (!needs_download())
        return done;

    content::KeyRequest request;
    fill_request(request, ask);
    request.sha256 = file_digest;
    const int64_t began = static_cast<int64_t>(std::time(nullptr));
    bool release_reread = false;
    uint32_t rate_limits = 0;
    for (;;) {
        if (stopped(shelf, ask.generation, cancel)) {
            quiet_stop(shelf, done);
            return done;
        }
        const content::KeyAnswer answer = content::ask_for_key(client, ask.api, request, cancel);
        // A Kingdoms key must be closed even if Cancel raced its arrival.
        const auto report = [&](content::KeyResult result, uint64_t bytes) {
            if (answer.key)
                post_key_result(
                    client,
                    ask.api,
                    answer.key->download,
                    result,
                    bytes,
                    began,
                    ask.game == ReplayGame::kingdoms ? nullptr : cancel
                );
        };
        if (stopped(shelf, ask.generation, cancel)) {
            if (ask.game == ReplayGame::kingdoms)
                report(content::KeyResult::cancelled, 0);
            quiet_stop(shelf, done);
            return done;
        }
        if (answer.kind == content::KeyAnswer::Kind::browser_check) {
            clear_live_note(shelf);
            done.how = CorePrimeShelf::FileHow::failed;
            done.notice = CorePrimeShelf::FileNotice::browser;
            return done;
        }
        if (answer.kind == content::KeyAnswer::Kind::key && answer.key) {
            clear_live_note(shelf);
            const content::IssuedKey issued = *answer.key;
            std::vector<uint8_t> body;
            const http::Response response = fetch_get(
                client, url::url_text(issued.url), body, replay_data::most_file_bytes, cancel
            );
            if (stopped(shelf, ask.generation, cancel) ||
                response.failure == http::Failure::cancelled) {
                if (ask.game == ReplayGame::kingdoms)
                    report(content::KeyResult::cancelled, body.size());
                quiet_stop(shelf, done);
                return done;
            }
            const auto give_up = [&](CorePrimeShelf::FileHow how,
                                     CorePrimeShelf::FileNotice notice) {
                report(content::KeyResult::failed, body.size());
                done.how = how;
                done.notice = notice;
            };
            if (response.failure != http::Failure::none || response.status != 200) {
                give_up(CorePrimeShelf::FileHow::offline, CorePrimeShelf::FileNotice::offline);
                return done;
            }
            if ((ask.game == ReplayGame::kingdoms && body.size() != ask.size) ||
                (ask.recognised && !ask.recognised(body)) ||
                sha256::digest_of(body) != file_digest) {
                give_up(CorePrimeShelf::FileHow::mismatch, CorePrimeShelf::FileNotice::mismatch);
                return done;
            }
            if (!commit_bytes(*placed, body)) {
                give_up(CorePrimeShelf::FileHow::failed, CorePrimeShelf::FileNotice::not_saved);
                return done;
            }
            report(content::KeyResult::installed, body.size());
            done.how = CorePrimeShelf::FileHow::saved;
            done.relative = placed->relative;
            return done;
        }
        if (answer.kind == content::KeyAnswer::Kind::challenge && answer.challenge) {
            const content::Challenge challenge = *answer.challenge;
            CorePrimeShelf::LiveNote note;
            note.kind = CorePrimeShelf::LiveNote::Kind::challenge;
            note.id = ask.id;
            note.code = challenge.code;
            note.address =
                challenge.address.empty() ? url::url_text(challenge.verify) : challenge.address;
            set_live_note(shelf, std::move(note));
            uint32_t polls = 0;
            bool solved = false;
            while (polls < kPollLimit) {
                const int64_t now = static_cast<int64_t>(std::time(nullptr));
                if (challenge.expires > 0 && now >= challenge.expires) {
                    clear_live_note(shelf);
                    done.how = CorePrimeShelf::FileHow::failed;
                    done.notice = CorePrimeShelf::FileNotice::expired;
                    return done;
                }
                uint32_t seconds = challenge.poll_seconds;
                if (seconds < 2)
                    seconds = 2;
                if (seconds > 30)
                    seconds = 30;
                if (!wait_out(shelf, ask.generation, cancel, seconds * 1000)) {
                    quiet_stop(shelf, done);
                    return done;
                }
                std::string why;
                const std::optional<content::ChallengeState> state =
                    content::poll_challenge(client, ask.api, challenge.code, cancel, &why);
                ++polls;
                if (stopped(shelf, ask.generation, cancel)) {
                    quiet_stop(shelf, done);
                    return done;
                }
                if (!state)
                    continue;
                if (*state == content::ChallengeState::solved) {
                    solved = true;
                    break;
                }
                if (*state == content::ChallengeState::expired) {
                    clear_live_note(shelf);
                    done.how = CorePrimeShelf::FileHow::failed;
                    done.notice = CorePrimeShelf::FileNotice::expired;
                    return done;
                }
            }
            if (!solved) {
                clear_live_note(shelf);
                done.how = CorePrimeShelf::FileHow::failed;
                done.notice = CorePrimeShelf::FileNotice::expired;
                return done;
            }
            clear_live_note(shelf);
            continue;
        }
        if (answer.kind == content::KeyAnswer::Kind::not_offered &&
            answer.error.error == kReleaseMismatch && !release_reread) {
            release_reread = true;
            bool network = false;
            const std::optional<replay_data::FeedEntry> again =
                read_entry_now(client, ask, cancel, network);
            if (stopped(shelf, ask.generation, cancel)) {
                quiet_stop(shelf, done);
                return done;
            }
            if (network || !again) {
                done.how =
                    network ? CorePrimeShelf::FileHow::offline : CorePrimeShelf::FileHow::failed;
                done.notice = network ? CorePrimeShelf::FileNotice::offline
                                      : CorePrimeShelf::FileNotice::server;
                done.message = answer.error.message;
                return done;
            }
            done.have_entry = true;
            done.entry = *again;
            ask.revision = again->revision;
            ask.sha = again->replay.sha256;
            ask.size = again->replay.size;
            const std::optional<sha256::Digest> next = sha256::parse_hex(ask.sha);
            if (!next) {
                done.how = CorePrimeShelf::FileHow::failed;
                done.notice = CorePrimeShelf::FileNotice::no_file;
                return done;
            }
            file_digest = *next;
            request.release = ask.revision;
            request.sha256 = file_digest;
            if (!again->map_name.empty())
                ask.title = again->map_name;
            else if (!again->title.empty())
                ask.title = again->title;
            else
                ask.title = again->id;
            if (!needs_download())
                return done;
            continue;
        }
        if (answer.error.error == kReplaysUnavailable) {
            clear_live_note(shelf);
            done.how = CorePrimeShelf::FileHow::unavailable;
            done.notice = CorePrimeShelf::FileNotice::unavailable;
            return done;
        }
        if (answer.kind == content::KeyAnswer::Kind::not_offered &&
            answer.error.error == kUnknownPackage) {
            clear_live_note(shelf);
            done.how = CorePrimeShelf::FileHow::removed;
            return done;
        }
        if (answer.kind == content::KeyAnswer::Kind::not_offered &&
            answer.error.error == kReleaseMismatch) {
            clear_live_note(shelf);
            done.how = CorePrimeShelf::FileHow::failed;
            done.notice = CorePrimeShelf::FileNotice::server;
            done.message = answer.error.message;
            return done;
        }
        if (answer.kind == content::KeyAnswer::Kind::not_offered ||
            answer.kind == content::KeyAnswer::Kind::refused) {
            clear_live_note(shelf);
            done.how = CorePrimeShelf::FileHow::failed;
            done.notice = CorePrimeShelf::FileNotice::server;
            done.message = answer.error.message.empty() ? answer.detail : answer.error.message;
            return done;
        }
        if (answer.kind == content::KeyAnswer::Kind::rate_limited) {
            if (rate_limits >= kRateReasks) {
                clear_live_note(shelf);
                done.how = CorePrimeShelf::FileHow::failed;
                done.notice = answer.error.message.empty() ? CorePrimeShelf::FileNotice::offline
                                                           : CorePrimeShelf::FileNotice::server;
                done.message = answer.error.message;
                return done;
            }
            ++rate_limits;
            uint32_t seconds = answer.error.retry_after_seconds;
            if (seconds == 0)
                seconds = kRetryAfterDefaultSeconds;
            if (seconds > kRetryAfterCapSeconds)
                seconds = kRetryAfterCapSeconds;
            CorePrimeShelf::LiveNote note;
            note.kind = CorePrimeShelf::LiveNote::Kind::rate;
            note.id = ask.id;
            note.seconds = seconds;
            set_live_note(shelf, std::move(note));
            if (!wait_out(shelf, ask.generation, cancel, seconds * 1000)) {
                quiet_stop(shelf, done);
                return done;
            }
            clear_live_note(shelf);
            continue;
        }
        clear_live_note(shelf);
        done.how = CorePrimeShelf::FileHow::offline;
        done.notice = CorePrimeShelf::FileNotice::offline;
        if (!answer.error.message.empty()) {
            done.how = CorePrimeShelf::FileHow::failed;
            done.notice = CorePrimeShelf::FileNotice::server;
            done.message = answer.error.message;
        }
        return done;
    }
}

void core_prime_worker(void* argument) {
    auto& shelf = *static_cast<CorePrimeShelf*>(argument);
    http::Client client;
    for (;;) {
        CorePrimeShelf::Ask ask;
        {
            base::threads::LockGuard held(shelf.mutex);
            while (!shelf.stop && shelf.waiting.empty())
                shelf.wake.wait(shelf.mutex);
            if (shelf.stop)
                return;
            ask = std::move(shelf.waiting.front());
            shelf.waiting.erase(shelf.waiting.begin());
        }
        if (shelf.cancel.load())
            continue;
        CorePrimeShelf::Done done;
        if (ask.kind == CorePrimeShelf::AskKind::list)
            done = fetch_list(client, ask, &shelf.cancel);
        else if (ask.kind == CorePrimeShelf::AskKind::entry)
            done = fetch_entry_done(client, ask, &shelf.cancel);
        else if (ask.kind == CorePrimeShelf::AskKind::locate)
            done = locate_file(ask);
        else if (ask.kind == CorePrimeShelf::AskKind::battle)
            done = fetch_battle(client, ask, &shelf.cancel);
        else
            continue;
        {
            base::threads::LockGuard held(shelf.mutex);
            if (shelf.stop)
                return;
            shelf.done.push_back(std::move(done));
        }
    }
}

/// Files wait here, so a list or a card is read while a check or a 429 waits.
void core_prime_file_worker(void* argument) {
    auto& shelf = *static_cast<CorePrimeShelf*>(argument);
    http::Client client;
    for (;;) {
        CorePrimeShelf::Ask ask;
        {
            base::threads::LockGuard held(shelf.mutex);
            while (!shelf.stop && shelf.file_waiting.empty())
                shelf.file_wake.wait(shelf.mutex);
            if (shelf.stop)
                return;
            ask = std::move(shelf.file_waiting.front());
            shelf.file_waiting.erase(shelf.file_waiting.begin());
            shelf.file_running = true;
            shelf.file_running_id = ask.id;
        }
        CorePrimeShelf::Done done;
        const uint64_t generation = ask.generation;
        if (shelf.file_generation.load() != generation) {
            done.kind = CorePrimeShelf::AskKind::file;
            done.id = ask.id;
            done.watch = ask.watch;
            done.quiet = true;
            clear_live_note(shelf);
        } else {
            const uint32_t slot = shelf.file_slot.fetch_xor(1) & 1U;
            std::atomic<bool>& flag = shelf.file_cancel_flag[slot];
            flag.store(false);
            if (shelf.file_generation.load() != generation) {
                flag.store(true);
                done.kind = CorePrimeShelf::AskKind::file;
                done.id = ask.id;
                done.watch = ask.watch;
                done.quiet = true;
                clear_live_note(shelf);
            } else {
                done = fetch_file(client, shelf, ask, &flag);
            }
        }
        {
            base::threads::LockGuard held(shelf.mutex);
            shelf.file_running = false;
            if (shelf.file_running_id == ask.id)
                shelf.file_running_id.clear();
            if (shelf.stop)
                return;
            shelf.done.push_back(std::move(done));
        }
    }
}

std::string shown_title(const replay_data::FeedEntry& entry) {
    if (!entry.map_name.empty())
        return entry.map_name;
    if (!entry.title.empty())
        return entry.title;
    return entry.id;
}

library::ReplayRow row_from(const replay_data::FeedEntry& entry, std::string_view mine_handle) {
    library::ReplayRow row;
    row.replay = entry.replay;
    row.replay.map = shown_title(entry);
    row.replay.path = entry.id;
    row.downloads = entry.downloads;
    const replay_shelf::LocalWhen when = replay_shelf::local_when(entry.recorded);
    row.day = when.day;
    row.minute = when.minute;
    // The list says each player's result and kills, so a Core Prime row needs
    // no index pass and shows no Reading… chip. It has no losses. No player
    // recorded it on this computer, so the row itself shows no result, and a
    // player who only watched has neither, as the index pass leaves them.
    if (entry.tkd.sha256.empty() && entry.players.size() == row.replay.players.size()) {
        row.standings.resize(entry.players.size());
        for (std::size_t place = 0; place < entry.players.size(); ++place) {
            const replay_data::FeedPlayer& player = entry.players[place];
            if (player.side == "watcher")
                continue;
            library::PlayerStanding& standing = row.standings[place];
            if (player.result == "won")
                standing.result = library::RecordedResult::won;
            else if (player.result == "lost")
                standing.result = library::RecordedResult::lost;
            if (player.kills && *player.kills >= 0 && *player.kills <= int64_t{UINT32_MAX}) {
                standing.known = true;
                standing.kills_only = true;
                standing.kills = static_cast<uint32_t>(*player.kills);
            }
            if (!mine_handle.empty() && base::text::iequals(player.name, mine_handle)) {
                if (player.result == "won")
                    row.recorded = library::RecordedResult::won;
                else if (player.result == "lost")
                    row.recorded = library::RecordedResult::lost;
            }
        }
    }
    return row;
}

} // namespace

void destroy_core_prime_shelf(CorePrimeShelf* shelf) noexcept {
    if (shelf == nullptr)
        return;
    bool join = false;
    bool join_file = false;
    {
        base::threads::LockGuard held(shelf->mutex);
        shelf->stop = true;
        join = shelf->started;
        join_file = shelf->file_started;
    }
    shelf->file_cancel_flag[0].store(true);
    shelf->file_cancel_flag[1].store(true);
    shelf->file_generation.fetch_add(1);
    shelf->cancel.store(true);
    shelf->wake.notify_all();
    shelf->file_wake.notify_all();
    if (join)
        base::threads::join_thread(shelf->thread);
    if (join_file)
        base::threads::join_thread(shelf->file_thread);
    delete shelf;
}

CorePrimeShelf& ReplayFeed::core_prime_shelf() {
    if (!core_prime)
        core_prime.reset(new CorePrimeShelf());
    return *core_prime;
}

namespace {

bool ensure_core_worker(CorePrimeShelf& shelf) {
    base::threads::LockGuard held(shelf.mutex);
    if (!shelf.started) {
        if (!base::threads::start_thread(shelf.thread, core_prime_worker, &shelf))
            return false;
        shelf.started = true;
    }
    if (!shelf.file_started) {
        if (!base::threads::start_thread(shelf.file_thread, core_prime_file_worker, &shelf))
            return false;
        shelf.file_started = true;
    }
    return true;
}

CorePrimeShelf::Ask base_ask(const ReplayAccess& source) {
    CorePrimeShelf::Ask ask;
    ask.origin = feed_origin_of(source);
    if (const std::optional<url::Url> api = download_api_of(source)) {
        ask.api = *api;
        ask.have_api = true;
    }
    ask.recordings = source.recordings;
    ask.language = source.language;
    ask.game = source.game;
    ask.recognised = source.recognised;
    ask.install = source.install(kCorePrimeId);
    return ask;
}

} // namespace

/// Applies worker results on the main thread, including a pending Watch.
struct CorePrimeHost {
    static void watch_saved_core(
        ReplayFeed& host,
        const ReplayAccess& source,
        const std::string& id,
        const std::string& relative
    );
    static void apply_done(ReplayFeed& host, const ReplayAccess& source, CorePrimeShelf::Done done);
};

namespace {

std::string file_sentence(const library::Library& model, const CorePrimeShelf::Done& done) {
    using Notice = CorePrimeShelf::FileNotice;
    switch (done.notice) {
    case Notice::no_file:
        return list_sentence(model, library::words::core_replay_no_file);
    case Notice::not_saved:
        return list_sentence(model, library::words::core_replay_not_saved);
    case Notice::mismatch:
        return list_sentence(model, library::words::core_file_differs);
    case Notice::unavailable:
        return list_sentence(model, library::words::core_replays_unavailable);
    case Notice::browser:
        return library::filled(
            model.text, content::server_check_words, {{"registry", "Core Prime"}}
        );
    case Notice::expired:
        return list_sentence(model, library::words::core_check_expired);
    case Notice::offline:
        return list_sentence(model, library::words::core_offline);
    case Notice::server:
        return done.message.empty() ? list_sentence(model, library::words::core_offline)
                                    : done.message;
    case Notice::none:
        break;
    }
    if (done.how == CorePrimeShelf::FileHow::mismatch)
        return list_sentence(model, library::words::core_file_differs);
    if (done.how == CorePrimeShelf::FileHow::unavailable)
        return list_sentence(model, library::words::core_replays_unavailable);
    if (done.how == CorePrimeShelf::FileHow::offline || done.message.empty())
        return list_sentence(model, library::words::core_offline);
    return done.message;
}

std::string live_sentence(const library::Library& model, const CorePrimeShelf::LiveNote& note) {
    if (note.kind == CorePrimeShelf::LiveNote::Kind::challenge) {
        return library::filled(
            model.text,
            library::words::core_enter_code,
            {{"address", note.address}, {"code", note.code}}
        );
    }
    if (note.kind == CorePrimeShelf::LiveNote::Kind::rate) {
        const std::string seconds = std::to_string(note.seconds);
        return library::filled(model.text, library::words::core_try_again, {{"seconds", seconds}});
    }
    return {};
}

void remember_planets(CorePrimeShelf& shelf, const std::vector<replay_data::FeedEntry>& items) {
    for (const replay_data::FeedEntry& entry : items) {
        if (entry.planet.empty())
            continue;
        bool known = false;
        for (const std::string& planet : shelf.planets) {
            if (planet == entry.planet)
                known = true;
        }
        if (!known)
            shelf.planets.push_back(entry.planet);
    }
}

void remember_saved(CorePrimeShelf& shelf, const std::string& id, const std::string& relative) {
    if (id.empty() || relative.empty())
        return;
    for (const CorePrimeShelf::SavedHere& saved : shelf.saved) {
        if (saved.id == id)
            return;
    }
    CorePrimeShelf::SavedHere saved;
    saved.id = id;
    saved.relative = relative;
    shelf.saved.push_back(std::move(saved));
}

void clear_refusal(library::Library& model, std::string_view id) {
    if (model.replays.refused_path == id)
        library::refuse_replay(model, {}, {});
}

/// A failed page waits. The rows already shown stay. An empty first page says
/// why nothing is there. A 503 stays failed, so the next frame does not ask.
void fail_list(CorePrimeShelf::Cache& cache, const CorePrimeShelf::Done& done) {
    const bool first = done.after.empty();
    const bool unavailable = done.failure.error == kReplaysUnavailable || done.http_status == 503;
    if (first && cache.items.empty()) {
        cache.have = false;
        cache.next.clear();
        cache.offline = false;
        cache.unreadable = false;
        cache.unavailable = false;
        if (done.network)
            cache.offline = true;
        else if (unavailable)
            cache.unavailable = true;
        else
            cache.unreadable = true;
    }
    const Backoff wait = backoff_for(
        cache.wait_ms,
        done.http_status,
        done.retry_after_seconds,
        unavailable || done.http_status == 429
    );
    cache.failed = true;
    cache.failed_ms = platform::tick_ms();
    cache.delay_ms = wait.delay_ms;
    cache.wait_ms = wait.next_wait_ms;
}

} // namespace

namespace {

/// The button follows the file that is running, or the next one queued.
void promote_download(CorePrimeShelf& shelf) {
    base::threads::LockGuard held(shelf.mutex);
    if (!shelf.downloading_id.empty())
        return;
    if (!shelf.file_running_id.empty()) {
        shelf.downloading_id = shelf.file_running_id;
        return;
    }
    if (!shelf.file_waiting.empty())
        shelf.downloading_id = shelf.file_waiting.front().id;
}

} // namespace

void CorePrimeHost::apply_done(
    ReplayFeed& host, const ReplayAccess& source, CorePrimeShelf::Done done
) {
    CorePrimeShelf& shelf = host.core_prime_shelf();
    if (done.kind == CorePrimeShelf::AskKind::list) {
        if (source.game == ReplayGame::kingdoms) {
            shelf.confirmed = done.status == replay_data::FeedStatus::page;
            shelf.unsupported = done.status == replay_data::FeedStatus::unavailable;
            if (shelf.unsupported) {
                shelf.caches.clear();
                shelf.insert_entry.reset();
                shelf.select_after.clear();
            }
        }
        CorePrimeShelf::Cache& cache = ensure_cache(shelf, done.key);
        cache.loading = false;
        cache.next_loading = false;
        const bool page = !done.network && done.status == replay_data::FeedStatus::page;
        if (!page) {
            fail_list(cache, done);
            return;
        }
        const bool first = done.after.empty();
        // A page that arrived after the player asked for this list again waits
        // for that first page, which replaces what is held.
        if (!first && cache.refresh)
            return;
        remember_planets(shelf, done.page.items);
        merge_items(cache.items, std::move(done.page.items), first && cache.refresh);
        cache.total = done.page.total;
        cache.next = std::move(done.page.next);
        cache.have = true;
        cache.fetched_ms = platform::tick_ms();
        cache.offline = false;
        cache.unreadable = false;
        cache.unavailable = false;
        cache.failed = false;
        cache.wait_ms = kBackoffMinMs;
        cache.delay_ms = kBackoffMinMs;
        if (first)
            cache.refresh = false;
        if (shelf.insert_entry) {
            bool held = false;
            for (const replay_data::FeedEntry& item : cache.items) {
                if (item.id == shelf.insert_entry->id)
                    held = true;
            }
            if (!held)
                cache.items.insert(cache.items.begin(), *shelf.insert_entry);
            if (shelf.select_after.empty())
                shelf.insert_entry.reset();
        }
        return;
    }
    if (done.kind == CorePrimeShelf::AskKind::battle) {
        if (done.key != shelf.battle.key)
            return;
        shelf.battle.loading = false;
        const bool page = !done.network && done.status == replay_data::FeedStatus::page;
        if (!page) {
            const bool unavailable =
                done.failure.error == kReplaysUnavailable || done.http_status == 503;
            const Backoff wait = backoff_for(
                shelf.battle.wait_ms,
                done.http_status,
                done.retry_after_seconds,
                unavailable || done.http_status == 429
            );
            shelf.battle.failed = true;
            shelf.battle.failed_ms = platform::tick_ms();
            shelf.battle.delay_ms = wait.delay_ms;
            shelf.battle.wait_ms = wait.next_wait_ms;
            shelf.battle.listing = library::CoreListing::asking;
            return;
        }
        shelf.battle.failed = false;
        shelf.battle.wait_ms = kBackoffMinMs;
        shelf.battle.delay_ms = kBackoffMinMs;
        shelf.battle.id.clear();
        shelf.battle.listing = library::CoreListing::absent;
        for (const replay_data::FeedEntry& item : done.page.items) {
            if (item.game_id == shelf.battle.game_id && !item.game_id.empty()) {
                shelf.battle.listing = library::CoreListing::listed;
                shelf.battle.id = item.id;
                break;
            }
        }
        return;
    }
    if (done.kind == CorePrimeShelf::AskKind::entry) {
        if (shelf.detail_id == done.id)
            shelf.detail_id.clear();
        if (done.network || done.status != replay_data::FeedStatus::entry) {
            if (done.status == replay_data::FeedStatus::error &&
                done.failure.error == kUnknownReplay) {
                drop_entry(shelf, done.id);
            } else {
                const Backoff wait = backoff_for(
                    shelf.detail_wait_ms,
                    done.http_status,
                    done.retry_after_seconds,
                    done.failure.error == kReplaysUnavailable || done.http_status == 503
                );
                shelf.detail_failed = done.id;
                shelf.detail_failed_ms = platform::tick_ms();
                shelf.detail_delay_ms = wait.delay_ms;
                shelf.detail_wait_ms = wait.next_wait_ms;
            }
            if (shelf.watch_after == done.id) {
                shelf.watch_after.clear();
                shelf.watch_relative.clear();
                library::refuse_replay(
                    host.screen.model,
                    done.id,
                    list_sentence(host.screen.model, library::words::core_offline)
                );
            }
            return;
        }
        store_entry(shelf, done.entry);
        if (done.insert && done.have_entry) {
            shelf.insert_entry = done.entry;
            shelf.select_after = done.entry.id;
        }
        if (shelf.watch_after == done.id) {
            const std::string id = done.id;
            const std::string relative = shelf.watch_relative;
            shelf.watch_after.clear();
            shelf.watch_relative.clear();
            CorePrimeHost::watch_saved_core(host, source, id, relative);
        }
        return;
    }
    if (done.kind == CorePrimeShelf::AskKind::locate) {
        if (shelf.locate_id == done.id)
            shelf.locate_id.clear();
        if (done.how == CorePrimeShelf::FileHow::already)
            remember_saved(shelf, done.id, done.relative);
        else if (!done.id.empty()) {
            bool known = false;
            for (const std::string& missed : shelf.locate_missed) {
                if (missed == done.id)
                    known = true;
            }
            if (!known)
                shelf.locate_missed.push_back(done.id);
        }
        return;
    }

    if (done.quiet) {
        if (shelf.downloading_id == done.id) {
            shelf.downloading_id.clear();
            shelf.watch_when_saved = false;
        }
        if (source.game == ReplayGame::kingdoms && source.open)
            library::refuse_replay(
                host.screen.model,
                done.id,
                list_sentence(host.screen.model, library::words::core_download_cancelled)
            );
        else
            clear_refusal(host.screen.model, done.id);
        promote_download(shelf);
        return;
    }
    if (done.have_entry)
        store_entry(shelf, done.entry);
    if (shelf.downloading_id == done.id) {
        shelf.downloading_id.clear();
        const bool watch = done.watch || shelf.watch_when_saved;
        shelf.watch_when_saved = false;
        done.watch = watch;
    }
    if (done.how == CorePrimeShelf::FileHow::saved ||
        done.how == CorePrimeShelf::FileHow::already) {
        remember_saved(shelf, done.id, done.relative);
        clear_refusal(host.screen.model, done.id);
        if (done.how == CorePrimeShelf::FileHow::saved)
            source.scan();
        if (done.watch)
            CorePrimeHost::watch_saved_core(host, source, done.id, done.relative);
        promote_download(shelf);
        return;
    }
    if (done.how == CorePrimeShelf::FileHow::removed) {
        drop_entry(shelf, done.id);
        promote_download(shelf);
        return;
    }
    library::refuse_replay(host.screen.model, done.id, file_sentence(host.screen.model, done));
    promote_download(shelf);
}

void CorePrimeHost::watch_saved_core(
    ReplayFeed& host, const ReplayAccess& source, const std::string& id, const std::string& relative
) {
    CorePrimeShelf& shelf = host.core_prime_shelf();
    const std::optional<replay_data::FeedEntry> entry = entry_copy(shelf, id);
    if (!entry) {
        library::refuse_replay(
            host.screen.model, id, list_sentence(host.screen.model, library::words::core_offline)
        );
        return;
    }
    if (!entry->needs_present) {
        shelf.watch_after = id;
        shelf.watch_relative = relative;
        CorePrimeShelf::Ask ask = base_ask(source);
        ask.kind = CorePrimeShelf::AskKind::entry;
        ask.id = id;
        ask.watch = true;
        shelf.detail_id = id;
        post_ask(shelf, std::move(ask));
        return;
    }
    const fs::path recordings = source.recordings;
    const std::optional<fs::path> file = replay_shelf::replay_file(recordings, relative);
    if (!file) {
        library::refuse_replay(
            host.screen.model,
            id,
            std::string(library::shown(host.screen.model.text, replay_data::file_unreadable))
        );
        return;
    }
    replay_data::Replay replay = entry->replay;
    replay.path = id;
    replay.map = shown_title(*entry);
    source.watch(relative, *file, replay);
}

void ReplayFeed::publish(library::ReplayInputs& inputs) {
    const auto& model = screen.model;
    if (inputs.kingdoms_sharing)
        inputs.share_available = core_prime && core_prime->confirmed;
    if (!core_prime)
        return;
    const CorePrimeShelf& shelf = *core_prime;
    inputs.core_rows.clear();
    inputs.planets.clear();
    inputs.core_total = 0;
    inputs.core_loading = false;
    inputs.core_offline = false;
    inputs.core_unreadable = false;
    inputs.core_unavailable = false;
    inputs.core_notice.clear();
    inputs.core_downloading = !shelf.downloading_id.empty();
    inputs.core_download_id = shelf.downloading_id;
    inputs.core_download_waiting = shelf.download_waiting;
    inputs.core_queued.clear();
    {
        // The file worker takes the first of these when it starts one.
        base::threads::LockGuard held(core_prime->mutex);
        for (const CorePrimeShelf::Ask& ask : core_prime->file_waiting) {
            if (ask.id != shelf.downloading_id)
                inputs.core_queued.push_back(ask.id);
        }
    }
    inputs.core_latest_total.reset();
    inputs.core_longest_total.reset();
    inputs.core_downloads_total.reset();
    inputs.core_planet_total.reset();
    inputs.core_mine_total.reset();
    inputs.core_battle = shelf.battle.active;
    inputs.core_listing =
        shelf.battle.active ? shelf.battle.listing : library::CoreListing::unknown;
    inputs.core_listing_path = shelf.battle.path;
    inputs.core_listing_id = shelf.battle.id;
    const auto counted = [&](std::string_view key) -> std::optional<int64_t> {
        const CorePrimeShelf::Cache* found = cache_for(shelf, key);
        if (found != nullptr && found->have)
            return found->total;
        return std::nullopt;
    };
    inputs.core_latest_total = counted("newest");
    inputs.core_longest_total = counted("longest");
    inputs.core_downloads_total = counted("downloads");
    if (!model.replays.planet.empty())
        inputs.core_planet_total = counted("newest\n" + model.replays.planet);
    const std::string handle = model.inputs.replays.core_handle;
    if (!handle.empty())
        inputs.core_mine_total = counted("newest\nplayer=" + handle);
    inputs.planets = shelf.planets;
    std::sort(inputs.planets.begin(), inputs.planets.end());
    const CorePrimeShelf::Cache* cache = cache_for(shelf, shelf.shown_key);
    if (cache == nullptr)
        return;
    inputs.core_total = cache->total;
    inputs.core_loading = cache->loading && cache->items.empty() && !cache->offline &&
                          !cache->unreadable && !cache->unavailable;
    inputs.core_offline = cache->offline && cache->items.empty();
    inputs.core_unreadable = cache->unreadable && cache->items.empty();
    inputs.core_unavailable = cache->unavailable && cache->items.empty();
    if (shelf.unsupported) {
        inputs.core_loading = false;
        inputs.core_unreadable = false;
        inputs.core_notice = list_sentence(model, library::words::core_no_kingdoms);
        return;
    }
    inputs.core_rows.reserve(cache->items.size());
    std::string_view mine;
    constexpr std::string_view mine_key = "newest\nplayer=";
    if (shelf.shown_key.starts_with(mine_key))
        mine = std::string_view(shelf.shown_key).substr(mine_key.size());
    for (const replay_data::FeedEntry& entry : cache->items) {
        library::ReplayRow row = row_from(entry, mine);
        if (shelf.gaps && shelf.gaps->id == entry.id)
            row.gaps = shelf.gaps->gaps;
        for (const CorePrimeShelf::SavedHere& saved : shelf.saved) {
            if (saved.id == entry.id) {
                row.saved_here = true;
                break;
            }
        }
        inputs.core_rows.push_back(std::move(row));
    }
}

void ReplayFeed::download(const ReplayAccess& source, const std::string& id, bool watch) {
    auto& model = screen.model;
    auto& model_revision = screen.model_revision;
    if (!replay_data::replay_id_ok(id))
        return;
    if (!watch && model.inputs.replays.core_download_waiting &&
        model.inputs.replays.core_download_id == id) {
        cancel_download();
        return;
    }
    CorePrimeShelf& shelf = core_prime_shelf();
    if (!ensure_core_worker(shelf)) {
        shelf.worker_failed = true;
        core_log("Core Prime's replays could not be read");
        library::refuse_replay(model, id, list_sentence(model, library::words::core_offline));
        ++model_revision;
        return;
    }
    const std::optional<replay_data::FeedEntry> entry = entry_copy(shelf, id);
    if (!entry)
        return;
    CorePrimeShelf::Ask ask = base_ask(source);
    if (!ask.have_api) {
        library::refuse_replay(model, id, list_sentence(model, library::words::core_offline));
        ++model_revision;
        return;
    }
    ask.kind = CorePrimeShelf::AskKind::file;
    ask.id = id;
    ask.watch = watch;
    ask.revision = entry->revision;
    ask.sha = entry->replay.sha256;
    ask.size = entry->replay.size;
    ask.title = shown_title(*entry);
    ask.recorded = entry->recorded;
    // A replay already saved here plays from its file, so another replay's
    // check or 429 does not hold its Watch. A file that has gone is fetched again.
    if (watch) {
        for (const CorePrimeShelf::SavedHere& saved : shelf.saved) {
            if (saved.id != id)
                continue;
            const std::optional<fs::path> file =
                replay_shelf::replay_file(source.recordings, saved.relative);
            std::error_code missing;
            if (file && fs::is_regular_file(*file, missing) && !missing) {
                const std::string relative = saved.relative;
                CorePrimeHost::watch_saved_core(*this, source, id, relative);
                ++model_revision;
                return;
            }
            break;
        }
    }
    bool queued_now = false;
    {
        base::threads::LockGuard held(shelf.mutex);
        if (shelf.file_running_id == id || shelf.downloading_id == id) {
            if (watch)
                shelf.watch_when_saved = true;
            return;
        }
        for (CorePrimeShelf::Ask& held_ask : shelf.file_waiting) {
            if (held_ask.id != id)
                continue;
            if (watch)
                held_ask.watch = true;
            return;
        }
        ask.generation = shelf.file_generation.load();
        const bool idle = shelf.downloading_id.empty() && shelf.file_running_id.empty();
        shelf.file_waiting.push_back(std::move(ask));
        if (idle) {
            shelf.downloading_id = id;
            shelf.watch_when_saved = false;
        }
        queued_now = true;
    }
    if (!queued_now)
        return;
    shelf.file_wake.notify_all();
    publish(model.inputs.replays);
    library::update_replays(model);
    ++model_revision;
}

void ReplayFeed::open(const ReplayAccess& source, const std::string& id) {
    auto& model = screen.model;
    auto& model_revision = screen.model_revision;
    if (!replay_data::replay_id_ok(id))
        return;
    CorePrimeShelf& shelf = core_prime_shelf();
    if (!ensure_core_worker(shelf))
        return;
    CorePrimeShelf::Ask ask = base_ask(source);
    ask.kind = CorePrimeShelf::AskKind::entry;
    ask.id = id;
    ask.insert = true;
    shelf.detail_id = id;
    shelf.select_after = id;
    library::set_replay_source(model, library::ReplaySource::core_prime);
    if (!post_ask(shelf, std::move(ask)))
        return;
    ++model_revision;
}

void ReplayFeed::cancel_download() {
    auto& model = screen.model;
    auto& model_revision = screen.model_revision;
    if (!core_prime)
        return;
    CorePrimeShelf& shelf = *core_prime;
    bool running = false;
    {
        base::threads::LockGuard held(shelf.mutex);
        shelf.file_cancel_flag[0].store(true);
        shelf.file_cancel_flag[1].store(true);
        const uint64_t next = shelf.file_generation.fetch_add(1) + 1;
        std::vector<CorePrimeShelf::Ask> kept;
        kept.reserve(shelf.file_waiting.size());
        for (CorePrimeShelf::Ask& ask : shelf.file_waiting) {
            if (!shelf.file_running && ask.id == shelf.downloading_id)
                continue;
            ask.generation = next;
            kept.push_back(std::move(ask));
        }
        shelf.file_waiting = std::move(kept);
        running = shelf.file_running;
        if (!running) {
            shelf.note = {};
            shelf.downloading_id.clear();
            shelf.watch_when_saved = false;
            if (!shelf.file_running_id.empty())
                shelf.downloading_id = shelf.file_running_id;
            else if (!shelf.file_waiting.empty())
                shelf.downloading_id = shelf.file_waiting.front().id;
        }
    }
    shelf.file_wake.notify_all();
    if (!running) {
        shelf.download_waiting = false;
        shelf.noted_id.clear();
        shelf.noted_sentence.clear();
        if (model.inputs.replays.kingdoms_sharing)
            library::refuse_replay(
                model,
                model.inputs.replays.core_download_id,
                list_sentence(model, library::words::core_download_cancelled)
            );
        else
            clear_refusal(model, model.inputs.replays.core_download_id);
    }
    publish(model.inputs.replays);
    library::update_replays(model);
    ++model_revision;
}

namespace {

bool registered_kind(const replay_data::Replay& replay, std::string& kind_id) {
    if (replay.game_id.empty() || replay.kind.empty())
        return false;
    for (const replay_data::Kind& kind : replay_data::registered_kinds()) {
        if (kind.id == replay.kind) {
            kind_id = kind.id;
            return true;
        }
    }
    return false;
}

std::string battle_player(const replay_data::Replay& replay) {
    for (const replay_data::Player& player : replay.players) {
        if (player.recorded_here && !player.name.empty())
            return player.name;
    }
    if (!replay.players.empty() && !replay.players.front().name.empty())
        return replay.players.front().name;
    return replay.recorded_by;
}

} // namespace

void ReplayFeed::sync_battle(const ReplayAccess& source, CorePrimeShelf& shelf, bool& changed) {
    auto& model = screen.model;
    const bool open = source.open;
    const library::ReplayRow* row = nullptr;
    if (open && model.replays.source == library::ReplaySource::computer && model.replays.selected)
        row = library::find_replay(model, *model.replays.selected);
    std::string kind_id;
    if (row == nullptr || !registered_kind(row->replay, kind_id)) {
        if (shelf.battle.active || shelf.battle.loading) {
            shelf.battle = {};
            changed = true;
        }
        return;
    }
    const std::string player = battle_player(row->replay);
    const std::string key = "battle\n" + player + "\n" + row->replay.game_id;
    if (!shelf.battle.active || shelf.battle.key != key) {
        shelf.battle = {};
        shelf.battle.active = true;
        shelf.battle.path = row->replay.path;
        shelf.battle.key = key;
        shelf.battle.player = player;
        shelf.battle.kind_id = kind_id;
        shelf.battle.game_id = row->replay.game_id;
        shelf.battle.listing = library::CoreListing::asking;
        changed = true;
    }
    if (shelf.battle.loading || shelf.battle.listing != library::CoreListing::asking)
        return;
    const uint32_t now = platform::tick_ms();
    if (shelf.battle.failed && now - shelf.battle.failed_ms < shelf.battle.delay_ms)
        return;
    CorePrimeShelf::Ask ask = base_ask(source);
    ask.kind = CorePrimeShelf::AskKind::battle;
    ask.key = shelf.battle.key;
    ask.player = shelf.battle.player;
    ask.kind_id = shelf.battle.kind_id;
    ask.game_id = shelf.battle.game_id;
    shelf.battle.loading = true;
    if (!post_ask(shelf, std::move(ask)))
        shelf.battle.loading = false;
    else
        changed = true;
}

void ReplayFeed::pump(const ReplayAccess& source) {
    auto& model = screen.model;
    auto& model_revision = screen.model_revision;
    const bool open = source.open;
    const bool kingdoms = source.game == ReplayGame::kingdoms;
    const bool online = model.replays.source == library::ReplaySource::core_prime;
    // Ask also on the local page, before offering Share for a .tkd.
    const bool wanted = open && (kingdoms ? model.tab == library::Tab::replays : online);
    // A battle on this computer asks the feed whether Core Prime lists it,
    // even while the Core Prime list itself is not showing.
    const bool local_card = open && model.replays.source == library::ReplaySource::computer &&
                            model.replays.selected.has_value();
    if (!core_prime && !wanted && !local_card)
        return;
    CorePrimeShelf& shelf = core_prime_shelf();
    std::vector<CorePrimeShelf::Done> ready;
    {
        base::threads::LockGuard held(shelf.mutex);
        ready.swap(shelf.done);
    }
    bool changed = !ready.empty();
    for (CorePrimeShelf::Done& done : ready)
        CorePrimeHost::apply_done(*this, source, std::move(done));

    CorePrimeShelf::LiveNote note;
    {
        base::threads::LockGuard held(shelf.mutex);
        note = shelf.note;
    }
    if (note.kind == CorePrimeShelf::LiveNote::Kind::none) {
        if (!shelf.noted_id.empty() && shelf.downloading_id == shelf.noted_id) {
            clear_refusal(model, shelf.noted_id);
            changed = true;
        }
        shelf.noted_id.clear();
        shelf.noted_sentence.clear();
    } else {
        const std::string sentence = live_sentence(model, note);
        if (shelf.noted_id != note.id || shelf.noted_sentence != sentence) {
            library::refuse_replay(model, note.id, sentence);
            shelf.noted_id = note.id;
            shelf.noted_sentence = std::move(sentence);
            changed = true;
        }
    }
    const bool waiting_now = (note.kind == CorePrimeShelf::LiveNote::Kind::challenge ||
                              note.kind == CorePrimeShelf::LiveNote::Kind::rate) &&
                             note.id == shelf.downloading_id;
    if (shelf.download_waiting != waiting_now) {
        shelf.download_waiting = waiting_now;
        changed = true;
    }

    // Closing the Library stops a check or a Retry-After. Switching list does not.
    if (!open) {
        bool running = false;
        bool queued_files = false;
        {
            base::threads::LockGuard held(shelf.mutex);
            running = shelf.file_running;
            queued_files = !shelf.file_waiting.empty();
        }
        if (running || queued_files || !shelf.downloading_id.empty()) {
            {
                base::threads::LockGuard held(shelf.mutex);
                shelf.file_cancel_flag[0].store(true);
                shelf.file_cancel_flag[1].store(true);
                shelf.file_generation.fetch_add(1);
                shelf.file_waiting.clear();
                running = shelf.file_running;
                if (!running) {
                    shelf.note = {};
                    shelf.downloading_id.clear();
                }
            }
            shelf.file_wake.notify_all();
            if (!running) {
                shelf.watch_when_saved = false;
                shelf.download_waiting = false;
                shelf.noted_id.clear();
                shelf.noted_sentence.clear();
            }
            changed = true;
        }
    }

    if (!kingdoms)
        sync_battle(source, shelf, changed);
    const bool busy = !shelf.downloading_id.empty() || !shelf.watch_after.empty();
    const bool battle_busy = shelf.battle.active || shelf.battle.loading;
    if (!wanted && !busy && !battle_busy) {
        shelf.was_wanted = false;
        if (changed) {
            publish(model.inputs.replays);
            library::update_replays(model);
            ++model_revision;
        }
        return;
    }
    if (!ensure_core_worker(shelf)) {
        if (!shelf.worker_failed) {
            shelf.worker_failed = true;
            core_log("Core Prime's replays could not be read");
        }
        shelf.was_wanted = wanted;
        if (wanted) {
            CorePrimeShelf::Cache& cache =
                ensure_cache(shelf, query_key_of(model, model.inputs.replays.core_handle));
            shelf.shown_key = cache.key;
            if (cache.items.empty())
                cache.offline = true;
            publish(model.inputs.replays);
            library::update_replays(model);
            ++model_revision;
        }
        return;
    }

    if (wanted) {
        const std::string key = query_key_of(model, model.inputs.replays.core_handle);
        const bool shown_again = shelf.shown_key != key || !shelf.was_wanted ||
                                 (kingdoms && online && !shelf.was_online);
        shelf.was_online = online;
        shelf.shown_key = key;
        CorePrimeShelf::Cache& cache = ensure_cache(shelf, key);
        if (shown_again) {
            // A filter, the switch or opening the Library may ask at once.
            cache.refresh = true;
            cache.failed = false;
            cache.wait_ms = kBackoffMinMs;
            shelf.detail_failed.clear();
            shelf.detail_wait_ms = kBackoffMinMs;
        }
        const uint32_t now = platform::tick_ms();
        if ((!cache.have || cache.refresh) && !cache.loading && may_retry(cache, now)) {
            CorePrimeShelf::Ask ask = base_ask(source);
            ask.kind = CorePrimeShelf::AskKind::list;
            ask.key = key;
            cache.loading = true;
            post_ask(shelf, std::move(ask));
            changed = true;
        }
        if (cache.have && !cache.refresh && !cache.next.empty() && !cache.next_loading && online &&
            screen.state.core_near_end && may_retry(cache, now)) {
            CorePrimeShelf::Ask ask = base_ask(source);
            ask.kind = CorePrimeShelf::AskKind::list;
            ask.key = key;
            ask.after = cache.next;
            cache.next_loading = true;
            post_ask(shelf, std::move(ask));
            changed = true;
        }
        if (!shelf.detail_failed.empty() && now - shelf.detail_failed_ms >= shelf.detail_delay_ms)
            shelf.detail_failed.clear();
        if (online && model.replays.selected && shelf.detail_id.empty()) {
            const std::string& selected = *model.replays.selected;
            const std::optional<replay_data::FeedEntry> entry = entry_copy(shelf, selected);
            if (entry && !entry->needs_present && shelf.detail_failed != selected &&
                shelf.watch_after != selected) {
                CorePrimeShelf::Ask ask = base_ask(source);
                ask.kind = CorePrimeShelf::AskKind::entry;
                ask.id = selected;
                shelf.detail_id = selected;
                post_ask(shelf, std::move(ask));
                changed = true;
            }
        }
        if (online && model.replays.selected && shelf.locate_id.empty()) {
            const std::string& selected = *model.replays.selected;
            bool known = false;
            for (const CorePrimeShelf::SavedHere& saved : shelf.saved) {
                if (saved.id == selected)
                    known = true;
            }
            if (!known) {
                for (const std::string& missed : shelf.locate_missed) {
                    if (missed == selected)
                        known = true;
                }
            }
            const std::optional<replay_data::FeedEntry> located = entry_copy(shelf, selected);
            if (!known && located && !located->replay.sha256.empty() &&
                shelf.downloading_id != selected) {
                CorePrimeShelf::Ask ask = base_ask(source);
                ask.kind = CorePrimeShelf::AskKind::locate;
                ask.id = selected;
                ask.sha = located->replay.sha256;
                ask.size = located->replay.size;
                ask.title = shown_title(*located);
                ask.recorded = located->recorded;
                shelf.locate_id = selected;
                if (!post_ask(shelf, std::move(ask)))
                    shelf.locate_id.clear();
                else
                    changed = true;
            }
        }
        if (source.stamp && model.replays.selected) {
            const std::optional<replay_data::FeedEntry> entry =
                entry_copy(shelf, *model.replays.selected);
            if (entry && entry->needs_present) {
                const bool empty_needs = entry->replay.needs.empty();
                uint64_t generation = 0;
                if (!empty_needs) {
                    if (const std::shared_ptr<const content::Snapshot> snapshot = source.snapshot())
                        generation = snapshot->generation;
                }
                const std::string install = source.stamp();
                if (!shelf.gaps || shelf.gaps->id != entry->id ||
                    shelf.gaps->generation != generation || shelf.gaps->install != install) {
                    CorePrimeShelf::Gaps gaps;
                    gaps.id = entry->id;
                    gaps.generation = generation;
                    gaps.install = install;
                    if (!empty_needs) {
                        replay_data::Replay replay = entry->replay;
                        replay.path = entry->id;
                        replay.map = shown_title(*entry);
                        gaps.gaps = source.gaps(replay);
                    }
                    shelf.gaps = std::move(gaps);
                    changed = true;
                }
            }
        }
    }
    shelf.was_wanted = wanted;
    if (!shelf.select_after.empty()) {
        const CorePrimeShelf::Cache* shown = cache_for(shelf, shelf.shown_key);
        bool there = false;
        if (shown != nullptr) {
            for (const replay_data::FeedEntry& item : shown->items) {
                if (item.id == shelf.select_after)
                    there = true;
            }
        }
        if (there) {
            library::set_replay_source(model, library::ReplaySource::core_prime);
            library::select_replay(model, shelf.select_after);
            shelf.select_after.clear();
            // The list on its way replaces the rows and may leave this one out.
            if (!shown->loading && !shown->refresh)
                shelf.insert_entry.reset();
            changed = true;
        }
    }

    if (!changed)
        return;
    publish(model.inputs.replays);
    library::update_replays(model);
    ++model_revision;
}

} // namespace oa::app::content
