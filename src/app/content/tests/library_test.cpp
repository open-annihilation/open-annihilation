// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library's package identities, expansion chooser, download footer and waiting checks.
#include "oa/app/content/library.hpp"
#include "oa/app/content/mod_checks.hpp"
#include "oa/test/check.hpp"

namespace {

namespace content = oa::app::content;
namespace catalogue = oa::data::catalogue;
namespace library = oa::ui::library;
using State = content::DownloadState;
using Phase = library::QueueItem::Phase;
using Scans = std::map<uint64_t, uint64_t>;

/// Checks that the catalogue and download point at the same kind of Library row.
void test_package(catalogue::Kind kind, library::Kind expected) {
    catalogue::Package package;
    package.kind = kind;
    package.id = "package";
    package.name = "Name";
    package.version = "1.2";
    package.revision = 4;
    package.release = 5;
    library::Inputs inputs;
    const content::Entry entry{"local", &package};
    content::Snapshot snapshot;
    snapshot.entries = {{}, entry};
    int described = 0;
    content::append_library_listings(
        inputs, snapshot, [&](library::Listing& row, const content::Entry& found) {
            ++described;
            OA_CHECK(found.package == &package);
            row.publisher = "Label";
        }
    );
    OA_CHECK(described == 1);
    OA_CHECK(inputs.listings.size() == 1);
    OA_CHECK(inputs.downloadable_expansions.empty());
    if (!inputs.listings.empty()) {
        const auto& listing = inputs.listings.front();
        OA_CHECK(listing.publisher == "Label");
        OA_CHECK(listing.kind == expected);
        OA_CHECK(listing.registry == "local");
        OA_CHECK(listing.key == "package");
        OA_CHECK(listing.name == "Name");
        OA_CHECK(listing.version == "1.2");
        OA_CHECK(listing.revision == 4);
        OA_CHECK(listing.release == 5);
    }

    catalogue::Package other = package;
    other.version = "3.0";
    catalogue::Package neighbour = package;
    neighbour.id = "different";
    neighbour.version = "2.0";
    snapshot.entries = {{"local", nullptr}, {"other", &other}, {"local", &neighbour}, entry};
    content::DownloadView queued;
    queued.target.registry = "local";
    queued.target.kind = kind;
    queued.target.key = "package";
    queued.target.name = "Name";
    queued.target.release = 5;
    queued.target.size = 210;
    queued.done = 93;
    queued.state = State::downloading;
    Scans scans;
    content::append_library_download(inputs, queued, &snapshot, scans, nullptr);
    OA_CHECK(scans.empty());
    OA_CHECK(inputs.queue.size() == 1);
    if (!inputs.queue.empty()) {
        const auto& item = inputs.queue.front();
        OA_CHECK(item.kind == expected);
        OA_CHECK(!item.expansion);
        OA_CHECK(item.registry == "local");
        OA_CHECK(item.key == "package");
        OA_CHECK(item.name == "Name");
        OA_CHECK(item.version == "1.2");
        OA_CHECK(item.release == 5);
        OA_CHECK(item.phase == Phase::downloading);
        OA_CHECK(item.done_bytes == 93);
        OA_CHECK(item.total_bytes == 210);
        OA_CHECK(!item.retryable);
    }
    queued.state = State::cancelled;
    content::append_library_download(inputs, queued, &snapshot, scans, nullptr);
    OA_CHECK(inputs.queue.size() == 1);
}

/// Keeps demos off both lists, even for active and completed downloads.
void test_installer() {
    library::Inputs inputs;
    Scans scans;
    catalogue::Package package;
    package.kind = catalogue::Kind::installer;
    package.id = "kingdoms-demo";
    content::Snapshot snapshot;
    snapshot.entries = {{"local", &package}};
    content::append_library_listings(inputs, snapshot, [](auto&, const auto&) { OA_CHECK(false); });
    OA_CHECK(inputs.listings.empty());
    OA_CHECK(inputs.downloadable_expansions.empty());
    content::DownloadView queued;
    queued.target.kind = catalogue::Kind::installer;
    queued.target.key = "kingdoms-demo";
    for (State state : {State::downloading, State::cancelled, State::failed, State::done}) {
        queued.state = state;
        content::append_library_download(inputs, queued, nullptr, scans, nullptr);
    }
    OA_CHECK(inputs.queue.empty());
    OA_CHECK(scans.empty());
}

/// Lists expansions in the chooser and the footer, remembering the first scan after completion.
void test_expansion() {
    library::Inputs inputs;
    catalogue::Package package;
    package.kind = catalogue::Kind::expansion;
    package.id = "extra";
    package.name = "Extra";
    package.version = "1.1";
    package.size = 42;
    package.file = "extra.oaexp";
    package.sha256[0] = 8;
    package.extends = {"totala"};
    content::Snapshot snapshot;
    snapshot.entries = {{"local", &package}};
    content::append_library_listings(inputs, snapshot, [](auto&, const auto&) { OA_CHECK(false); });
    OA_CHECK(inputs.listings.empty());
    OA_CHECK(inputs.downloadable_expansions.size() == 1);
    if (!inputs.downloadable_expansions.empty()) {
        const auto& offered = inputs.downloadable_expansions.front();
        OA_CHECK(offered.registry == "local");
        OA_CHECK(offered.id == "extra");
        OA_CHECK(offered.name == "Extra");
        OA_CHECK(offered.version == "1.1");
        OA_CHECK(offered.size == 42);
        OA_CHECK(offered.file == "extra.oaexp");
        OA_CHECK(offered.sha256[0] == 8);
        OA_CHECK(offered.extends.size() == 1 && offered.extends.front() == "totala");
    }
    Scans scans;
    content::DownloadView queued;
    queued.item = 31;
    queued.target.kind = catalogue::Kind::expansion;
    queued.state = State::done;
    for (uint64_t generation : {7u, 8u}) {
        inputs.installed_generation = generation;
        inputs.queue.clear();
        content::append_library_download(inputs, queued, nullptr, scans, nullptr);
        OA_CHECK(inputs.queue.size() == 1);
        if (!inputs.queue.empty()) {
            const auto& item = inputs.queue.front();
            OA_CHECK(item.expansion);
            OA_CHECK(item.phase == Phase::installed);
            OA_CHECK(item.finished_scan == 7);
        }
    }
    OA_CHECK(scans.contains(31));
}

/// Offers retry only when a new request could succeed.
void test_failure(content::DownloadFailure failure, bool retryable) {
    library::Inputs inputs;
    content::DownloadView queued;
    queued.state = State::failed;
    queued.failure = failure;
    Scans scans;
    content::append_library_download(inputs, queued, nullptr, scans, nullptr);
    OA_CHECK(inputs.queue.size() == 1);
    if (!inputs.queue.empty()) {
        const auto& item = inputs.queue.front();
        OA_CHECK(item.phase == Phase::failed);
        OA_CHECK(!item.problem.empty());
        OA_CHECK(item.retryable == retryable);
    }
}

/// A second choice of a waiting package takes its place; another package or kind waits its turn.
void test_waiting_checks() {
    const auto check = [](const char* id, oa::app::CheckKind kind, uint8_t loadout) {
        oa::app::MutatorCheck job;
        job.id = id;
        job.kind = kind;
        job.key.emplace();
        job.key->loadout[0] = loadout;
        return job;
    };
    using Kind = oa::app::CheckKind;
    std::vector<oa::app::MutatorCheck> waiting;
    content::wait_turn(waiting, check("range", Kind::mutator, 1));
    content::wait_turn(waiting, check("speed", Kind::mutator, 2));
    content::wait_turn(waiting, check("range", Kind::brain, 3));
    content::wait_turn(waiting, check("range", Kind::mutator, 4));
    std::vector<uint8_t> order;
    for (const auto& job : waiting)
        order.push_back(job.key->loadout[0]);
    OA_CHECK((order == std::vector<uint8_t>{4, 2, 3}));
}

} // namespace

int main() {
    test_package(catalogue::Kind::oamod, library::Kind::mod);
    test_package(catalogue::Kind::oamap, library::Kind::map_pack);
    test_package(catalogue::Kind::oalang, library::Kind::language);
    test_package(catalogue::Kind::oamut, library::Kind::mutator);
    test_package(catalogue::Kind::oabrain, library::Kind::brain);
    test_package(catalogue::Kind::oakeys, library::Kind::key_layout);
    test_package(catalogue::Kind::oagfx, library::Kind::graphics_pack);
    test_installer();
    test_expansion();
    test_failure(content::DownloadFailure::install_id_off, false);
    test_failure(content::DownloadFailure::not_offered, false);
    test_failure(content::DownloadFailure::unreachable, true);
    test_waiting_checks();
    return oa::test::check_exit_status();
}
