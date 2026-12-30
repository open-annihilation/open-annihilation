// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/content/expansion.hpp"

#include "oa/app/package_install/oaexp.hpp"
#include "oa/data/languages/interface_text.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <vector>

namespace oa::app::content {

namespace bundles = data::content_bundles;
namespace fs = std::filesystem;

std::string war_room_version(const fs::path& user) {
    const auto* bundle = bundles::find_bundle(war_room_package);
    if (!bundle || user.empty())
        return {};
    const auto folder = expansion_folder(user, *bundle);
    const auto record = bundles::read_bundle_folder_record(folder, nullptr);
    if (!record.package || !bundles::record_complete(*bundle, record))
        return {};
    std::string version;
    for (const auto& file : bundle->files) {
        std::ifstream input(folder / std::string(file.copy_name), std::ios::binary);
        std::vector<uint8_t> bytes(file.size + 1);
        input.read(
            reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
        bytes.resize(static_cast<std::size_t>(input.gcount()));
        const auto recorded =
            std::ranges::find(record.files, file.copy_name, &bundles::ContentRecordFile::copy_name);
        const auto digest = base::sha256::digest_of(bytes);
        if (!bundles::size_allowed(file, bytes.size()) || !bundles::known_hash(file, digest) ||
            recorded == record.files.end() || recorded->digest != digest)
            return {};
        if (&file == &bundle->files.front())
            version.assign(bytes.begin(), bytes.end() - 1);
    }
    return version;
}

void refresh_expansions(Service& service, bool own_check) {
    if (!own_check) {
        service.refresh(RefreshReason::check_now);
        return;
    }
    if (const auto snapshot = service.snapshot()) {
        for (const RegistryView& row : snapshot->registries) {
            const bool built_in = row.registry.origin != data::registry::Origin::added;
            if (registry_reached(built_in, own_check) && row.registry.enabled)
                service.refresh(RefreshReason::check_now, row.registry.descriptor.id);
        }
    }
}

bool refreshing_expansions(const Service& service) {
    const auto snapshot = service.snapshot();
    return snapshot && std::ranges::any_of(snapshot->registries, &RegistryView::refreshing);
}

std::optional<ListedPackage>
listed_expansion(const Service& service, const ExpansionEntryAsk& ask) {
    const auto snapshot = service.snapshot();
    if (!snapshot)
        return std::nullopt;
    for (const Entry& row : snapshot->entries) {
        if (!row.package || row.package->kind != data::catalogue::Kind::expansion ||
            row.package->id != ask.key || (!ask.registry.empty() && row.registry != ask.registry) ||
            !registry_reached(row.reviewed, ask.own_check))
            continue;
        return ListedPackage{
            row.registry, row.package->version, row.package->release, row.package->sha256
        };
    }
    return std::nullopt;
}

fs::path expansion_folder(const fs::path& user, const bundles::Bundle& bundle) {
    return user / std::string(bundles::managed_expansions_folder) /
           std::string(bundle.extends.front()) / std::string(bundle.id);
}

bundles::PackageCheck compare_expansion(
    const fs::path& user, const bundles::Bundle& bundle, const ListedPackage& package
) {
    const auto record = bundles::read_bundle_folder_record(expansion_folder(user, bundle), nullptr);
    return bundles::check_installed_package(bundle, record, package.sha256);
}

bool entry_timed_out(int64_t& began) {
    constexpr int64_t unanswered_ms = 30000;
    const auto elapsed = std::chrono::steady_clock::now().time_since_epoch();
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
    if (began == 0)
        began = now;
    return now - began >= unanswered_ms;
}

std::optional<ExpansionProgress> watch_expansion(Downloads& downloads, uint64_t id, EntryWay way) {
    auto items = downloads.view();
    auto found = std::ranges::find(items, id, &DownloadView::item);
    if (found == items.end())
        return std::nullopt;
    ExpansionProgress progress;
    progress.state = found->state;
    switch (found->state) {
    case DownloadState::challenge:
        if (way == EntryWay::player)
            break;
        downloads.cancel(id);
        progress.state = DownloadState::failed;
        found->failure = DownloadFailure::server_check;
        found->detail.clear();
        [[fallthrough]];
    case DownloadState::failed:
        if (found->failure == DownloadFailure::none)
            found->failure = DownloadFailure::install_failed;
        progress.failure = failure_message(*found, &data::languages::interface_text);
        break;
    case DownloadState::cancelled:
        break;
    case DownloadState::done:
    case DownloadState::verifying:
    case DownloadState::handing_over:
    case DownloadState::installing:
        progress.percent = 100;
        break;
    default:
        if (found->target.size)
            progress.percent =
                static_cast<int>(std::min<uint64_t>(100, found->done * 100 / found->target.size));
        break;
    }
    return progress;
}

bool install_game_expansion(
    const fs::path& file,
    const fs::path& user,
    std::string_view game,
    const package_install::Origin& origin,
    std::string_view opened_id,
    fs::path* installed,
    package_install::Problem& problem,
    const package_install::ChangeOptions& timing
) {
    const bool listed = origin.kind == package_install::OriginKind::catalogue;
    const auto* bundle =
        bundles::find_bundle(listed ? std::string_view(origin.catalogue_id) : opened_id);
    if (!bundle || bundle->kind != bundles::Kind::expansion ||
        !bundles::bundle_of_game(*bundle, game, false)) {
        problem.refusal = package_install::Refusal::manifest_errors;
        problem.detail = "That package is not for this game.";
        return false;
    }
    package_install::oaexp::PackageFrom from;
    if (listed)
        from = {origin.sha256, origin.release};
    return package_install::oaexp::install_expansion_package(
        file, user, origin.registry, *bundle, installed, problem, from, timing
    );
}

} // namespace oa::app::content
