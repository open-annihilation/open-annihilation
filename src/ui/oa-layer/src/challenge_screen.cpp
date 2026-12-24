// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which download's check shows, its window, and what its buttons ask of the
// queue.

#include "oa/ui/oa_layer/challenge_screen.hpp"

#include "oa/formats/url.hpp"
#include "oa/ui/engine_settings/challenge.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

namespace oa::ui::oa_layer {

namespace {

namespace content = oa::app::content;
namespace settings = oa::ui::engine_settings;
namespace url = oa::formats::url;

/// The Library's demos, whose downloads are not in the queue.
constexpr std::array demos{library::GameSlot::totala_demo, library::GameSlot::kingdoms_demo};

/// Returns the number a demo's download is followed by, past any the queue gives.
///
/// @param demo the demo
/// @return the number
constexpr uint64_t demo_item(library::GameSlot demo) noexcept {
    return UINT64_MAX - static_cast<uint64_t>(demo);
}

/// Returns the demo a download is.
///
/// @param item the download
/// @return the demo; nothing for a download of the queue
std::optional<library::GameSlot> demo_of(uint64_t item) noexcept {
    for (const auto demo : demos)
        if (item == demo_item(demo))
            return demo;
    return std::nullopt;
}

/// Returns a page's address without its scheme and its query.
///
/// @param page the page a registry gave
/// @return the host, a port that is not the scheme's own, and the path;
///     empty when the page is not a web address
std::string page_address(std::string_view page) {
    const auto parsed = url::parse_web_url(page);
    if (!parsed)
        return {};
    std::string address = parsed->host;
    if (parsed->port != (parsed->scheme == url::Scheme::http ? 80 : 443))
        address += ":" + std::to_string(parsed->port);
    return address + parsed->target.substr(0, parsed->target.find('?'));
}

/// Tells whether a check ran out before it was passed.
///
/// @param row the download
/// @return true when it did
bool ran_out(const content::DownloadView& row) noexcept {
    return row.state == content::DownloadState::failed &&
           row.failure == content::DownloadFailure::challenge_expired;
}

/// Tells whether a new window waits for the screen on top. A notice and a
/// question are the player's to answer first. A question that shows a
/// download's progress is not: that download may be the one that waits for
/// this check.
///
/// @param layer the layer
/// @return true when the window waits
bool waits_behind(const OaLayer& layer) {
    const LayerScreen* top = layer.top();
    if (const auto* question = dynamic_cast<const QuestionScreen*>(top))
        return question->question().progress < 0;
    return dynamic_cast<const NoticeScreen*>(top) != nullptr;
}

} // namespace

const content::DownloadView* ChallengeWatch::row_of(uint64_t item) const {
    const auto found = std::ranges::find(rows_, item, &content::DownloadView::item);
    return found == rows_.end() ? nullptr : &*found;
}

bool ChallengeWatch::dismissed(const content::DownloadView& row) const {
    const auto found = dismissed_.find(row.item);
    return found != dismissed_.end() && (!row.challenge || row.challenge->code == found->second);
}

ChallengeWatch::Subject ChallengeWatch::subject() const {
    // A check that waits comes first, then the window's own check once it
    // has run out, then the newest that ran out.
    for (const auto& row : rows_)
        if (row.state == content::DownloadState::challenge && row.challenge && !dismissed(row))
            return {&row, false};
    if (const auto* followed = row_of(shown_item_))
        return ran_out(*followed) && !dismissed(*followed) ? Subject{followed, true} : Subject{};
    Subject newest;
    for (const auto& row : rows_)
        if (ran_out(row) && !dismissed(row))
            newest = {&row, true};
    return newest;
}

void ChallengeWatch::cancel() {
    const auto* followed = row_of(shown_item_);
    if (followed == nullptr)
        return;
    dismissed_[followed->item] = followed->challenge ? followed->challenge->code : std::string();
    if (const auto demo = demo_of(followed->item)) {
        // A demo whose check ran out has stopped, and a press would start it.
        if (!ran_out(*followed) && queue_.press_demo)
            queue_.press_demo(*demo);
        return;
    }
    if (!queue_.cancel)
        return;
    const std::string registry = followed->target.registry;
    std::vector<uint64_t> cancelled{followed->item};
    for (const auto& row : rows_)
        if (row.item != followed->item && row.target.registry == registry &&
            row.state == content::DownloadState::waiting)
            cancelled.push_back(row.item);
    for (const uint64_t item : cancelled)
        queue_.cancel(item);
}

void ChallengeWatch::retry() {
    if (const auto demo = demo_of(shown_item_)) {
        if (queue_.press_demo)
            queue_.press_demo(*demo);
    } else if (queue_.retry) {
        queue_.retry(shown_item_);
    }
}

LayerScreen* ChallengeWatch::follow(
    OaLayer& layer, ChallengeQueue queue, const library::Games& games, bool playing
) {
    queue_ = std::move(queue);
    if (queue_.generation && queue_.items) {
        const uint64_t generation = queue_.generation();
        if (!read_ || generation != generation_)
            queued_ = queue_.items();
        generation_ = generation;
        read_ = true;
    }
    rows_ = queued_;
    for (const auto demo : demos) {
        const auto& check = games.rows[static_cast<std::size_t>(demo)].check;
        if (!check)
            continue;
        content::DownloadView row;
        row.item = demo_item(demo);
        row.target.registry_name = check->registry_name;
        row.state =
            check->expired ? content::DownloadState::failed : content::DownloadState::challenge;
        if (check->expired)
            row.failure = content::DownloadFailure::challenge_expired;
        row.challenge = content::ChallengeView{check->code, check->page, {}, 0};
        rows_.push_back(std::move(row));
    }

    // A Cancel holds until that download goes on or its code changes.
    std::erase_if(dismissed_, [this](const auto& closed) {
        const auto* row = row_of(closed.first);
        return row == nullptr || row->state == content::DownloadState::cancelled ||
               row->state == content::DownloadState::downloading ||
               row->state == content::DownloadState::done || !dismissed(*row);
    });

    auto* open = layer.find(settings::challenge_word);
    if (open == nullptr)
        open = layer.waiting(settings::challenge_word);
    const Subject found = subject();
    if (found.row != nullptr)
        shown_item_ = found.row->item;
    else if (!playing)
        shown_item_ = 0;
    if (found.row == nullptr || playing) {
        if (open != nullptr)
            layer.close(open);
        return nullptr;
    }

    settings::ChallengeWindow window;
    window.registry_name = found.row->target.registry_name;
    if (found.row->challenge) {
        page_ = found.row->challenge->verify_url;
        window.code = found.row->challenge->code;
        window.address = page_address(page_);
    }
    if (found.expired)
        window.status = settings::ChallengeWindow::Status::expired;
    window.can_open_browser = queue_.can_open;
    if (open != nullptr) {
        if (window != shown_) {
            auto& screen = static_cast<QuestionScreen&>(*open);
            screen.question() = settings::challenge_question(window);
            screen.changed();
        }
        shown_ = std::move(window);
        return nullptr;
    }

    shown_ = std::move(window);
    QuestionScreen::Host host;
    host.answer = [this, &layer](int32_t button) {
        const auto* asked =
            dynamic_cast<const QuestionScreen*>(layer.find(settings::challenge_word));
        if (asked == nullptr)
            return true;
        const std::string& id = asked->question().buttons[static_cast<std::size_t>(button)].id;
        if (id == settings::challenge_cancel_button) {
            cancel();
            return true;
        }
        // It stays up with its code until the registry has the answer.
        if (id == settings::challenge_try_again_button)
            retry();
        else if (queue_.open)
            queue_.open(page_);
        return false;
    };
    auto screen = std::make_unique<QuestionScreen>(
        layer, layer.view().game_screen, settings::challenge_question(shown_), std::move(host)
    );
    screen->show_on_any_menu();
    screen->show_focus();
    LayerScreen* made = screen.get();
    if (waits_behind(layer))
        layer.show_when_free(std::move(screen));
    else
        layer.push(std::move(screen));
    return made;
}

} // namespace oa::ui::oa_layer
