// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/mods/archive_mount.hpp"

#include "oa/data/mod_profile/files.hpp"

namespace oa::kingdoms::data::mods {

std::string installation_archive_refusal(
    const oa::data::mod_profile::ModProfile* profile,
    const std::filesystem::path& profile_file,
    std::span<const oa::DiscoveredArchive> discovered
) {
    if (profile == nullptr)
        return {};
    std::string archive_errors;
    for (const auto& archive : discovered) {
        const auto error = oa::data::mod_profile::installation_archive_error(
            profile_file, profile->layout.installation_archives, archive
        );
        if (!error || error->message.empty())
            continue;
        if (!archive_errors.empty())
            archive_errors += "\n  ";
        archive_errors += oa::data::mod_profile::format_diagnostic(*error);
    }
    if (archive_errors.empty())
        return {};
    return "the mod profile cannot be used:\n  " + archive_errors;
}

bool take_kingdoms_archives(oa::DiscoveryPlan& plan, const KingdomsArchiveMount& mount) {
    if (!mount.demo)
        plan.excluded_archives.emplace_back(std::string(mount.demo_archive));
    if (mount.profile != nullptr)
        plan.installation_archives = mount.profile->layout.installation_archives;
    if (!mount.mod_folder.empty())
        plan.unsigned_folders.push_back(mount.mod_folder);
    if (mount.store == nullptr)
        return false;
    const auto discovered = mount.store->discover(plan, mount.removable);
    if (mount.archives_mounted != nullptr) {
        for (const auto& archive : discovered) {
            if (archive.mounted)
                ++*mount.archives_mounted;
        }
    }
    const std::string problem =
        installation_archive_refusal(mount.profile, mount.profile_file, discovered);
    if (problem.empty())
        return true;
    if (mount.reject != nullptr)
        mount.reject(mount.reject_context, problem);
    return false;
}

} // namespace oa::kingdoms::data::mods
