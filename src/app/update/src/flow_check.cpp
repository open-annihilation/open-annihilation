// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The facts of one check for a new release: the feed a run reads, where a
// check keeps it and the line it logs. A fetched feed that names a ping
// address is reported there, at most once a check and once an hour, and
// nothing waits for the report.
#include "oa/app/update/flow.hpp"

#include "oa/app/content/settings.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/update/build.hpp"
#include "oa/app/update/page.hpp"
#include "oa/app/update/ping.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/first_run/first_run.hpp"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace update = oa::app::update;

/// Reports a check whose feed names a ping address, at most once a check and
/// once an hour, and writes the time of the report. A remembered result is
/// not a check. A labelled build, and one no release package is made for,
/// never reports. A run nobody watches, and one given a test feed, report
/// only to this machine. Nothing waits for the report.
///
/// @param game the game that is open
/// @param[in,out] values the preference values; the time is written here
/// @param[in,out] pinger the worker, made at the first report
/// @param latest the check's result
/// @param now seconds since 1970
void report_check(
    const UpdateGame& game,
    oa::platform::preferences::Values& values,
    std::unique_ptr<update::Pinger>& pinger,
    const update::CheckSnapshot& latest,
    int64_t now
) {
    if (latest.remembered || latest.feed == nullptr || !latest.feed->ping.has_value())
        return;
    if (latest.state != update::CheckState::up_to_date &&
        latest.state != update::CheckState::offered)
        return;
    const update::ThisBuild built = program_build();
    if (!update::build_reports(built))
        return;
    const oa::data::engine_feed::Ping& ping = *latest.feed->ping;
    const StartOptions& options = game.options();
    const bool test_run =
        options.update_feed.has_value() || options.unattended || options.headless_check;
    if (test_run && !update::local_address(ping.url)) {
        std::cerr << "open-annihilation: update check: not reported: this run reports only to "
                     "this machine\n";
        return;
    }
    if (!update::ping_due(update::read_pinged(values), now))
        return;
    update::PingReport report;
    report.version = built.version_text;
    report.platform = built.package;
    report.channel = latest.feed->channel;
    // The install ID goes only while that registry's switch is on and an ID
    // has been made; none is made here.
    const oa::app::content::InstallId id = oa::app::content::read_install_id(values, ping.registry);
    if (id.state == oa::app::content::InstallIdState::on)
        report.install_id = id.text;
    report.asked = latest.asked;
    report.game = game.reported_name();
    if (pinger == nullptr)
        pinger = std::make_unique<update::Pinger>();
    if (pinger->send(ping.url, report))
        update::write_pinged(values, now);
}

/// One line for a finished report.
void log_report(const update::PingSnapshot& reported) {
    if (reported.state == update::PingState::sent)
        std::cerr << "open-annihilation: update check: reported (" << reported.status << ")\n";
    else if (reported.state == update::PingState::failed)
        std::cerr << "open-annihilation: update check: the report failed: " << reported.failure
                  << '\n';
}

} // namespace

int64_t wall_seconds() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::seconds>(now).count();
}

update::Source
update_source(const StartOptions& options, const oa::platform::preferences::Values& values) {
    update::Source source;
    source.channel = update::run_channel(options.update_channel, values);
    if (options.update_feed.has_value()) {
        source.feed_url = *options.update_feed;
        source.test = true;
        source.keys.reserve(options.update_keys.size());
        for (const std::string& key : options.update_keys) {
            const std::size_t split = key.find('=');
            if (split == std::string::npos || split == 0)
                continue;
            update::FeedKey parsed;
            parsed.id = key.substr(0, split);
            parsed.text = key.substr(split + 1);
            source.keys.push_back(std::move(parsed));
        }
    }
    source.feed_url = update::channel_feed_address(source.feed_url, source.channel);
    return source;
}

bool may_check_for_release(
    const StartOptions& options, const oa::platform::preferences::Values& values
) {
    // An unattended or headless run stays quiet unless this run named a feed.
    if (!options.update_feed.has_value() && (options.unattended || options.headless_check))
        return false;
    return oa::ui::first_run::welcome_done(values);
}

update::ThisBuild program_build() {
    // SDL caches this string for the process. The caller does not free it.
    const char* const base = SDL_GetBasePath();
    if (base == nullptr)
        return update::this_build({});
    return update::this_build(path_from_utf8(base));
}

std::optional<fs::path> updates_folder(const StartOptions& options, std::string& failure) {
    try {
        const fs::path data =
            options.data_dir ? *options.data_dir : oa::platform::preferences::data_directory();
        return data / "updates";
    } catch (const std::exception& thrown) {
        failure = thrown.what();
        return std::nullopt;
    }
}

void log_update_check(int64_t release, const update::CheckSnapshot& latest) {
    if (latest.remembered) {
        if (latest.state == update::CheckState::offered && latest.offer.release != nullptr)
            std::cerr << "open-annihilation: update check: the stored feed offers "
                      << latest.offer.release->version_text << '\n';
        return;
    }
    if (latest.state == update::CheckState::up_to_date) {
        std::cerr << "open-annihilation: update check: up to date (release " << release << ")\n";
        return;
    }
    if (latest.state == update::CheckState::offered && latest.offer.release != nullptr) {
        std::cerr << "open-annihilation: update check: offered "
                  << latest.offer.release->version_text << " (release "
                  << latest.offer.release->release << ")\n";
        return;
    }
    if (latest.state == update::CheckState::failed) {
        std::cerr << "open-annihilation: update check: failed: " << latest.failure << '\n';
        return;
    }
    if (latest.state == update::CheckState::cancelled)
        std::cerr << "open-annihilation: update check: cancelled\n";
}

void UpdateFlow::follow_check() {
    if (update_->take_snapshot()) {
        if (const std::optional<int64_t> finished = update_->finished_at())
            game_->keep([this, &finished](oa::platform::preferences::Values& values) {
                update::write_checked(values, *finished);
                report_check(*game_, values, update_->pinger, update_->held, update_->now());
            });
    }
    if (update_->pinger == nullptr)
        return;
    const update::PingSnapshot reported = update_->pinger->snapshot();
    if (reported.generation == update_->seen_ping_generation)
        return;
    update_->seen_ping_generation = reported.generation;
    log_report(reported);
}

} // namespace oa::app
