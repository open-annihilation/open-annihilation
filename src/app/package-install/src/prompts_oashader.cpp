// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shader installs offer the same buttons and keep the same backups as
// graphics packs. A source refusal includes the file, line and reason.
#include "oashader.hpp"
#include "prompt_text.hpp"
#include "visual_package.hpp"

#include "oa/app/package_install/oagfx.hpp"

namespace oa::app::package_install::oashader {
namespace {

using detail::fill;
using detail::text_of;
using detail::tr;

/// Names the shader's files and folder, sharing ordinary archive errors with graphics packs.
std::string refusal_text(const Problem& problem) {
    switch (problem.refusal) {
    case Refusal::no_manifest:
        return tr("The package needs oashader.yaml at its top or inside one top folder.");
    case Refusal::manifest_too_large:
        return tr("The shader manifest is larger than 64 KiB.");
    case Refusal::manifest_errors:
        return tr("Check oashader.yaml.");
    case Refusal::outside_layout:
        return fill(
            "Only oashader.yaml and its source file belong in the package. Remove {file}.",
            {{"file", problem.subject}}
        );
    case Refusal::missing_entry:
    case Refusal::unfit:
        return problem.detail;
    case Refusal::not_a_pack:
        return fill(
            "The folder {name} does not hold this shader. It is left as it is.",
            {{"name", problem.subject}}
        );
    case Refusal::too_large:
    case Refusal::too_many_folders:
    case Refusal::bomb:
        return tr("The shader package is too large to unpack.");
    case Refusal::no_space:
        return tr("There is too little space on the disk holding your Shaders folder.");
    case Refusal::no_free_folder:
        return tr("Your Shaders folder has no free folder name for it.");
    case Refusal::busy:
        return tr("Another copy of Open Annihilation is changing your Shaders folder.");
    case Refusal::changed:
        return tr("The shader changed during installation. Open the file again.");
    default:
        return oagfx::refusal_text(problem);
    }
}

} // namespace

const KindPrompts prompts{
    .installing =
        [](const Incoming& incoming,
           uint64_t done,
           uint64_t total,
           InstallingPhase phase,
           std::string_view file) {
            auto made = oagfx::installing_prompt(incoming, done, total, phase, file);
            made.prompt.title = tr("INSTALLING SHADER");
            return made;
        },
    .question = [](const InstallPlan& plan,
                   const Incoming& incoming,
                   std::string_view file,
                   const std::filesystem::path&,
                   bool) { return oagfx::visual_question(plan, incoming, file, true); },
    .installed =
        [](const Incoming& incoming, const std::filesystem::path& folder, bool play) {
            auto made = oagfx::installed_prompt(incoming, folder, play);
            made.prompt.title = tr("SHADER INSTALLED");
            made.prompt.paragraphs.front() =
                text_of(fill("{name} is installed.", {{"name", incoming.name}}));
            return made;
        },
    .updated =
        [](Change change,
           const Incoming& now,
           const InstalledPackage& before,
           const std::filesystem::path& folder,
           const ChangeResult& result,
           bool play) {
            auto made = oagfx::updated_prompt(change, now, before, folder, result, play);
            made.prompt.title = tr("SHADER UPDATED");
            return made;
        },
    .refusal_text = refusal_text,
    .refused =
        [](std::string_view file, const Problem& problem, bool failed) {
            return detail::visual_refusal(
                "SHADER NOT INSTALLED", file, problem, refusal_text(problem), failed
            );
        },
};

} // namespace oa::app::package_install::oashader
