// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/mods/archive_mount.hpp"

#include "oa/platform/files.hpp"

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
        if (archive.mounted || archive.already_mounted || archive.hiding || archive.left_out ||
            archive.error.empty())
            continue;
        const std::string name = oa::platform::path_to_utf8(archive.path.filename());
        bool required = false;
        for (const auto& wanted : profile->layout.installation_archives)
            required = required || oa::same_archive_file_name(name, wanted);
        if (!required)
            continue;
        if (!archive_errors.empty())
            archive_errors += "\n  ";
        archive_errors += oa::data::mod_profile::format_diagnostic(
            oa::data::mod_profile::Diagnostic{
                oa::platform::path_to_utf8(profile_file),
                {},
                "layout.installation-archives",
                archive.error
            }
        );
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
