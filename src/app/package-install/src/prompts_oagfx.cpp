// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The oagfx kind's prompts: the English templates a graphics-pack install
// shows, looked up in the interface catalogue, then filled. PLAY NOW is
// never offered: installing a pack does not change the game.

#include "prompt_text.hpp"
#include "visual_package.hpp"

#include "oa/app/package_install/oagfx.hpp"
#include "oa/ui/game_files.hpp"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app::package_install::oagfx {

namespace fs = std::filesystem;
namespace settings = oa::ui::engine_settings;

using detail::add_button;
using detail::cancel_caption;
using detail::fill;
using detail::ok_caption;
using detail::open_folder_caption;
using detail::reinstall_caption;
using detail::replace_caption;
using detail::set_keys;
using detail::text_of;
using detail::tr;

namespace {

/// The Install button of a new pack the player opened.
constexpr std::string_view install_caption = "Install";

/// Returns a paragraph that shows a folder's path.
///
/// @param folder the folder
/// @return the paragraph
settings::NoticeParagraph path_of(const fs::path& folder) {
    return detail::shown_path(folder);
}

/// Returns a version as a player reads it.
///
/// @param version the version
/// @param revision its revision
/// @param with_revision true to name the revision
/// @return the text
std::string version_label(std::string_view version, int64_t revision, bool with_revision) {
    if (!with_revision)
        return std::string(version);
    if (revision == 0)
        return fill("{version} of an unknown revision", {{"version", std::string(version)}});
    return fill(
        "{version} revision {n}",
        {{"version", std::string(version)}, {"n", std::to_string(revision)}}
    );
}

/// Returns the sentence that names the kept version a replace removes.
///
/// @param backup what the .backup holds
/// @param with_revision whether to show the graphics pack revision
/// @return the sentence
std::string backup_removed(const InstalledPackage& backup, bool with_revision) {
    if (backup.kind != FolderKind::package)
        return fill("The version kept, which cannot be read, is removed.", {});
    return fill(
        "The version kept ({backup}) is removed.",
        {{"backup", version_label(backup.version, backup.revision, with_revision)}}
    );
}

/// Tells whether a question replaces a pack from another registry.
///
/// @param plan the plan
/// @param incoming the pack
/// @return true when both records are catalogues and their registries differ
bool other_registry(const InstallPlan& plan, const Incoming& incoming) {
    return incoming.origin.kind == OriginKind::catalogue && plan.installed.origin &&
           plan.installed.origin->kind == OriginKind::catalogue &&
           plan.installed.origin->registry != incoming.origin.registry;
}

/// Adds OPEN FOLDER and OK. PLAY NOW is not offered.
///
/// @param[in,out] made the prompt
void add_done_buttons(PackagePrompt& made) {
    add_button(made, open_folder_caption, Answer::open_folder);
    add_button(made, ok_caption, Answer::ok, true);
    set_keys(made, Answer::ok, Answer::ok, Answer::ok);
}

} // namespace

PackagePrompt installing_prompt(
    const Incoming& incoming,
    uint64_t done_bytes,
    uint64_t total_bytes,
    InstallingPhase phase,
    std::string_view file_name
) {
    PackagePrompt made{};
    made.prompt.title = tr("INSTALLING GRAPHICS PACK");
    if (phase == InstallingPhase::checking) {
        made.prompt.paragraphs.push_back(
            text_of(fill("Checking {file}...", {{"file", std::string(file_name)}}))
        );
        made.prompt.paragraphs.push_back(text_of(fill(
            "{done} of {total}",
            {{"done", oa::ui::game_files::size_text(done_bytes)},
             {"total", oa::ui::game_files::size_text(total_bytes)}}
        )));
    } else if (phase == InstallingPhase::placing) {
        made.prompt.paragraphs.push_back(text_of(fill("Putting the files in place...", {})));
    } else {
        made.prompt.paragraphs.push_back(text_of(fill(
            "Unpacking {title} {version}...",
            {{"title", incoming.name}, {"version", incoming.version}}
        )));
        made.prompt.paragraphs.push_back(text_of(fill(
            "{done} of {total}",
            {{"done", oa::ui::game_files::size_text(done_bytes)},
             {"total", oa::ui::game_files::size_text(total_bytes)}}
        )));
    }
    made.prompt.progress =
        total_bytes == 0 || phase == InstallingPhase::placing
            ? settings::prompt_progress_whole
            : static_cast<int32_t>(
                  done_bytes * static_cast<uint64_t>(settings::prompt_progress_whole) / total_bytes
              );
    add_button(made, cancel_caption, Answer::cancel);
    set_keys(made, Answer::cancel, Answer::cancel, Answer::cancel);
    return made;
}

PackagePrompt question_prompt(
    const InstallPlan& plan,
    const Incoming& incoming,
    std::string_view file_name,
    const fs::path&,
    bool
) {
    return visual_question(plan, incoming, file_name, false);
}

PackagePrompt visual_question(
    const InstallPlan& plan, const Incoming& incoming, std::string_view file_name, bool shader
) {
    PackagePrompt made{};
    auto& text = made.prompt.paragraphs;
    const InstalledPackage& installed = plan.installed;
    const std::string title = incoming.name;
    const std::string file(file_name);
    switch (plan.kind) {
    case PlanKind::ask_install:
        made.prompt.title = tr(shader ? "INSTALL SHADER" : "INSTALL GRAPHICS PACK");
        text.push_back(text_of(fill(
            shader ? "Install the shader {name} {version}?"
                   : "Install the graphics pack {name} {version}?",
            {{"name", title}, {"version", incoming.version}}
        )));
        add_button(made, cancel_caption, Answer::cancel);
        add_button(made, install_caption, Answer::alongside, true);
        set_keys(made, Answer::cancel, Answer::alongside, Answer::alongside);
        break;
    case PlanKind::ask_update:
        made.prompt.title = tr(shader ? "UPDATE SHADER" : "UPDATE GRAPHICS PACK");
        text.push_back(text_of(fill(
            "{title} {installed} is installed. Replace it with {incoming} from {file}?",
            {{"title", title},
             {"installed", installed.version},
             {"incoming", incoming.version},
             {"file", file}}
        )));
        text.push_back(
            text_of(fill("The version installed is kept, and can be brought back.", {}))
        );
        if (plan.backup)
            text.push_back(text_of(backup_removed(*plan.backup, !shader)));
        add_button(made, cancel_caption, Answer::cancel);
        add_button(made, replace_caption, Answer::replace, true);
        set_keys(
            made, Answer::cancel, Answer::replace, plan.backup ? Answer::cancel : Answer::replace
        );
        break;
    case PlanKind::ask_reinstall:
        made.prompt.title = tr(shader ? "REINSTALL SHADER" : "REINSTALL GRAPHICS PACK");
        text.push_back(text_of(fill(
            shader ? "{title} {version} is already installed. Install its files again from {file}?"
                   : "{title} {version}, revision {revision}, is already installed. Install its "
                     "files again from {file}?",
            {{"title", title},
             {"version", incoming.version},
             {"revision", std::to_string(incoming.revision)},
             {"file", file}}
        )));
        text.push_back(text_of(fill(
            "Files added to its folder, or changed, since it was installed are replaced or "
            "removed.",
            {}
        )));
        if (plan.backup) {
            if (plan.backup->kind == FolderKind::package)
                text.push_back(text_of(fill(
                    "The version kept, {backup}, stays.",
                    {{"backup",
                      version_label(plan.backup->version, plan.backup->revision, !shader)}}
                )));
            else
                text.push_back(text_of(fill("The version kept stays.", {})));
        }
        add_button(made, cancel_caption, Answer::cancel);
        add_button(made, reinstall_caption, Answer::reinstall, true);
        set_keys(made, Answer::cancel, Answer::reinstall, Answer::cancel);
        break;
    case PlanKind::ask_version:
        made.prompt.title = tr(shader ? "REPLACE SHADER" : "REPLACE GRAPHICS PACK");
        if (other_registry(plan, incoming))
            text.push_back(text_of(fill(
                "Replace {name} from {old} with the one from {new}?",
                {{"name", title},
                 {"old", installed.origin->registry},
                 {"new", incoming.origin.registry}}
            )));
        else
            text.push_back(text_of(fill(
                "{title} {installed} is installed. Replace it with {incoming} from {file}?",
                {{"title", title},
                 {"installed", installed.version},
                 {"incoming", incoming.version},
                 {"file", file}}
            )));
        text.push_back(
            text_of(fill("The version installed is kept, and can be brought back.", {}))
        );
        if (plan.backup)
            text.push_back(text_of(backup_removed(*plan.backup, !shader)));
        add_button(made, cancel_caption, Answer::cancel);
        add_button(made, replace_caption, Answer::replace, true);
        set_keys(
            made, Answer::cancel, Answer::replace, plan.backup ? Answer::cancel : Answer::replace
        );
        break;
    case PlanKind::install:
    case PlanKind::ask_alongside:
    case PlanKind::refuse:
        break;
    }
    return made;
}

PackagePrompt installed_prompt(const Incoming& incoming, const fs::path& folder, bool) {
    PackagePrompt made{};
    made.prompt.title = tr("GRAPHICS PACK INSTALLED");
    auto& text = made.prompt.paragraphs;
    text.push_back(text_of(fill(
        "{name} is installed. It changes how units are drawn. It does not change the game.",
        {{"name", incoming.name}}
    )));
    text.push_back(path_of(folder));
    add_done_buttons(made);
    return made;
}

PackagePrompt updated_prompt(
    Change change,
    const Incoming& now,
    const InstalledPackage& before,
    const fs::path& folder,
    const ChangeResult& result,
    bool
) {
    PackagePrompt made{};
    made.prompt.title = tr("GRAPHICS PACK UPDATED");
    auto& text = made.prompt.paragraphs;
    const bool same_version = now.version == before.version;
    const std::string new_label = version_label(now.version, now.revision, same_version);
    const std::string old_label = version_label(before.version, before.revision, same_version);
    switch (change) {
    case Change::replace:
    case Change::install:
        if (result.backup_kept)
            text.push_back(text_of(fill(
                "{title} is now {new}. {old} is kept, and can be brought back.",
                {{"title", now.name}, {"new", new_label}, {"old", old_label}}
            )));
        else
            text.push_back(
                text_of(fill("{title} is now {new}.", {{"title", now.name}, {"new", new_label}}))
            );
        break;
    case Change::reinstall:
        text.push_back(text_of(fill(
            "The files of {title} {version} were installed again.",
            {{"title", now.name}, {"version", now.version}}
        )));
        break;
    case Change::roll_back:
        if (result.backup_kept)
            text.push_back(text_of(fill(
                "{title} is back to {new}. {old} is kept, and can be brought back.",
                {{"title", now.name}, {"new", new_label}, {"old", old_label}}
            )));
        else
            text.push_back(text_of(
                fill("{title} is back to {new}.", {{"title", now.name}, {"new", new_label}})
            ));
        break;
    }
    text.push_back(path_of(folder));
    if (!result.left_over.empty()) {
        text.push_back(text_of(
            fill("{old} could not be kept as the earlier version; it is in:", {{"old", old_label}})
        ));
        text.push_back(path_of(result.left_over));
    }
    add_done_buttons(made);
    return made;
}

std::string refusal_text(const Problem& problem) {
    const std::string name = problem.subject;
    const auto size = [](uint64_t bytes) { return oa::ui::game_files::size_text(bytes); };
    switch (problem.refusal) {
    case Refusal::none:
    case Refusal::unreadable:
        return fill("It cannot be read.", {});
    case Refusal::not_zip:
        return fill("It is not a zip archive.", {});
    case Refusal::damaged:
        return name.empty()
                   ? fill("It is damaged.", {})
                   : fill("It is damaged: {name} does not unpack as recorded.", {{"name", name}});
    case Refusal::no_manifest:
        return fill("It holds no oagfx.yaml at its top, or in a single folder at its top.", {});
    case Refusal::manifest_too_large:
        return fill("Its oagfx.yaml is larger than 8 MiB.", {});
    case Refusal::manifest_errors:
        return fill("Its oagfx.yaml has errors:", {});
    case Refusal::unsafe_name:
        return fill("It holds a file it cannot unpack safely: {name}.", {{"name", name}});
    case Refusal::case_clash:
        return fill("It holds two names that differ only in case: {name}.", {{"name", name}});
    case Refusal::link:
        return fill("It holds a link to another file: {name}.", {{"name", name}});
    case Refusal::encrypted:
        return fill("It holds an encrypted file: {name}.", {{"name", name}});
    case Refusal::method:
        return fill(
            "It holds a file packed in a way it cannot unpack: {name}. Pack it again with "
            "standard (deflate) compression.",
            {{"name", name}}
        );
    case Refusal::too_large:
        return fill(
            "It unpacks to {size}, more than the {limit} a graphics pack may take.",
            {{"size", size(problem.size_bytes)}, {"limit", size(problem.limit_bytes)}}
        );
    case Refusal::bomb:
        return fill(
            "It unpacks to {size} from {packed}, far more than a graphics pack's files take.",
            {{"size", size(problem.size_bytes)}, {"packed", size(problem.limit_bytes)}}
        );
    case Refusal::too_many_folders:
        return fill(
            "It holds more than {limit} folders, more than a graphics pack may take.",
            {{"limit", std::to_string(max_package_folders)}}
        );
    case Refusal::no_space:
        return fill(
            "It needs {size} free, and the disk holding your Graphics folder has {free}.",
            {{"size", size(problem.size_bytes)}, {"free", size(problem.limit_bytes)}}
        );
    case Refusal::path_too_long:
        return problem.detail;
    case Refusal::reserved_id:
        if (name.starts_with("own-"))
            return fill("The id {id} is kept for your own changes.", {{"id", name}});
        return fill("Its id, {id}, cannot name a folder on Windows.", {{"id", name}});
    case Refusal::no_free_folder:
        return fill("Your Graphics folder has no free folder name for it.", {});
    case Refusal::not_placed:
        return fill(
            "Its files could not be put in place. Another program, such as a file sync or a "
            "virus scanner, may be using its files; try again in a moment.",
            {}
        );
    case Refusal::changed:
        return fill(
            "Your Graphics folder changed while this graphics pack was being installed; nothing "
            "was changed. Open the file again.",
            {}
        );
    case Refusal::busy:
        return fill(
            "Another copy of Open Annihilation is changing your Graphics folder. Try again once "
            "it has finished.",
            {}
        );
    case Refusal::unknown_kind:
        return fill("It is not a kind of package this game installs.", {});
    case Refusal::missing_entry:
        return fill("The pack names {name}, and it does not hold that file.", {{"name", name}});
    case Refusal::engine_unmet:
        return problem.detail.empty() ? fill("It needs a different Open Annihilation.", {})
                                      : problem.detail;
    case Refusal::unfit:
        return problem.detail.empty() ? fill("It cannot be read.", {}) : problem.detail;
    case Refusal::not_a_pack:
        return fill(
            "The folder {name} does not hold this graphics pack. It is left as it is.",
            {{"name", name}}
        );
    case Refusal::outside_layout:
        return fill(
            "The package holds {name}, outside the files a graphics pack may hold.",
            {{"name", name}}
        );
    default:
        return fill("It cannot be read.", {});
    }
}

PackagePrompt
refused_prompt(std::string_view file_name, const Problem& problem, bool change_failed) {
    return detail::visual_refusal(
        "GRAPHICS PACK NOT INSTALLED", file_name, problem, refusal_text(problem), change_failed
    );
}

} // namespace oa::app::package_install::oagfx

namespace oa::app::package_install::detail {

PackagePrompt visual_refusal(
    std::string_view title,
    std::string_view file_name,
    const Problem& problem,
    std::string reason,
    bool change_failed
) {
    PackagePrompt made{};
    constexpr std::size_t shown_diagnostics = 3;
    made.prompt.title = tr(title);
    auto& text = made.prompt.paragraphs;
    text.push_back(
        text_of(fill("{file} cannot be installed.", {{"file", std::string(file_name)}}))
    );
    text.push_back(text_of(std::move(reason)));
    if (problem.refusal == Refusal::manifest_errors)
        text.push_back(text_of(tr("This pack has problems:")));
    for (std::size_t index = 0; index < problem.lines.size() && index < shown_diagnostics; ++index)
        text.push_back(text_of(problem.lines[index]));
    if (problem.lines.size() > shown_diagnostics)
        text.push_back(text_of(fill(
            "And {n} more; the log has them all.",
            {{"n", std::to_string(problem.lines.size() - shown_diagnostics)}}
        )));
    if (change_failed && problem.refusal != Refusal::changed)
        text.push_back(text_of(fill("Nothing was changed.", {})));
    add_button(made, ok_caption, Answer::ok, true);
    set_keys(made, Answer::ok, Answer::ok, Answer::ok);
    return made;
}

} // namespace oa::app::package_install::detail
