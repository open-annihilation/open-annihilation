// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Carries out the Library's shared actions (library_actions.hpp).

#include "oa/ui/oa_layer/library_actions.hpp"

#include "oa/ui/library/prerequisites.hpp"
#include "oa/ui/library/update_question.hpp"
#include "oa/ui/library/use_question.hpp"
#include "oa/ui/oa_layer/key_editor_screen.hpp"
#include "oa/ui/oa_layer/key_use.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"

#include <utility>
#include <vector>

namespace oa::ui::oa_layer {

namespace {

namespace content = oa::app::content;
namespace library = oa::ui::library;

/// Queues one download and tells the player when it could not start.
///
/// @param host the Library's host
/// @param entry the package
/// @param reason why it is downloaded
/// @return true when it was queued
bool download(LibraryHost& host, const library::EntryId& entry, content::DownloadReason reason) {
    const LibraryHooks& hooks = host.hooks;
    std::string why;
    if (hooks.queue(hooks.context, entry, reason, why))
        return true;
    if (hooks.not_queued != nullptr)
        (void)hooks.not_queued(hooks.context, why, false);
    return false;
}

/// Asks GET WITH, then queues each step of the plan, prerequisites first.
///
/// @param host the Library's host
/// @param entry the package
void get_with(LibraryHost& host, const library::Entry& entry) {
    const library::GetPlan plan = library::get_plan(host.model, entry);
    if (!plan.blocked.empty() || plan.steps.size() < 2 || host.hooks.ask == nullptr)
        return;
    std::vector<library::EntryId> steps;
    for (const library::GetStep& step : plan.steps)
        steps.push_back(step.id);
    auto asked = library::get_with_question(host.model, entry);
    const int32_t confirm = asked.primary_button;
    host.hooks.ask(
        host.hooks.context,
        std::move(asked),
        [&hooks = host.hooks, steps = std::move(steps), confirm](int32_t button) {
            if (button != confirm)
                return true;
            std::string why;
            for (const library::EntryId& step : steps)
                if (!hooks.queue(hooks.context, step, content::DownloadReason::install, why))
                    return hooks.not_queued == nullptr ||
                           !hooks.not_queued(hooks.context, why, true);
            return true;
        }
    );
}

void update(LibraryHost& host, const library::EntryId& id, bool answered);

/// Asks the update question, whose UPDATE starts each entry's update.
///
/// @param host the Library's host
/// @param question the question
/// @param entries the entries, in list order
void ask_updates(
    LibraryHost& host,
    const library::UpdateQuestion& question,
    std::vector<library::EntryId> entries
) {
    ask_first(
        host.hooks,
        library::update_prompt(question, host.model.text),
        [&host, entries = std::move(entries)] {
            // The compact details page has no tabs. It would stay until a
            // later refresh dropped the row from Updates.
            if (host.hooks.update_leaves_details && host.state.details_page) {
                library::close_details(host.model);
                host.state.details_page = false;
                host.state.menu = library::MenuKind::none;
                host.state.details_scroll = 0;
                host.state.interaction.focus_shown = false;
                ++host.model_revision;
            }
            for (const library::EntryId& each : entries)
                update(host, each, true);
        }
    );
}

/// Starts an entry's update, or asks about it first.
///
/// @param host the Library's host
/// @param id the entry
/// @param answered the player answered UPDATE for it already
void update(LibraryHost& host, const library::EntryId& id, bool answered) {
    const LibraryHooks& hooks = host.hooks;
    const library::Entry* found = library::find_entry(host.model, id);
    if (found == nullptr || id.registry.empty())
        return;
    if (hooks.update_refusal != nullptr)
        if (auto refusal = hooks.update_refusal(hooks.context, *found)) {
            if (hooks.ask != nullptr)
                hooks.ask(hooks.context, std::move(*refusal), {});
            return;
        }
    if (!answered && found->update != nullptr) {
        const bool playing = found->installed != nullptr && found->installed->playing;
        if (const auto asked =
                library::update_question(*found, *found->update, playing, host.model.text)) {
            ask_updates(host, *asked, {id});
            return;
        }
    }
    if (download(host, id, content::DownloadReason::update) && hooks.update_queued != nullptr)
        hooks.update_queued(hooks.context, *found);
}

/// Applies USE from the Library's question, and tells where the layout is
/// now used in a notice whose Undo puts everything back.
///
/// @param host the Library's host
void use_layout(LibraryHost& host) {
    const auto used = library::key_use_result(host.model);
    if (!used || host.hooks.keys == nullptr)
        return;
    const auto undo = apply_key_use(
        host.hooks.keys(host.hooks.context), *used, host.model.key_use, host.model.inputs.played.id
    );
    auto told = key_use_notice(host.model, *used);
    library::close_key_use(host.model);
    host.rebuild(host.context, host);
    if (host.hooks.ask == nullptr)
        return;
    host.hooks.ask(host.hooks.context, std::move(told), [&host, undo](int32_t button) {
        if (button == key_use_undo_button) {
            undo_key_use(host.hooks.keys(host.hooks.context), undo);
            host.rebuild(host.context, host);
        }
        return true;
    });
}

} // namespace

void ask_first(const LibraryHooks& hooks, kit::Question asked, std::function<void()> go) {
    if (hooks.ask == nullptr)
        return;
    const int32_t confirm = asked.primary_button;
    hooks.ask(hooks.context, std::move(asked), [confirm, go = std::move(go)](int32_t button) {
        if (button == confirm)
            go();
        return true;
    });
}

bool act_on_library(LibraryHost& host, const library::ScreenResult& result) {
    if (result.action == library::Action::use_layout) {
        use_layout(host);
        return true;
    }
    if (!result.action || host.hooks.queue == nullptr)
        return false;
    const library::Entry* entry = library::find_entry(host.model, result.entry);
    switch (*result.action) {
    case library::Action::get:
        if (entry != nullptr && !result.entry.registry.empty())
            (void)download(host, result.entry, content::DownloadReason::install);
        return true;
    case library::Action::get_with:
        if (entry != nullptr)
            get_with(host, *entry);
        return true;
    case library::Action::update:
        update(host, result.entry, false);
        return true;
    case library::Action::update_all: {
        const library::UpdateAll all = library::update_all(host.model);
        for (const library::EntryId& each : all.at_once)
            update(host, each, false);
        if (all.question)
            ask_updates(host, *all.question, all.asking);
        return true;
    }
    default:
        return false;
    }
}

} // namespace oa::ui::oa_layer
