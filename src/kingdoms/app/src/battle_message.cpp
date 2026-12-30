// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "battle_message.hpp"

#include "oa/kingdoms/ui/language.hpp"

#include <ostream>
#include <stdexcept>
#include <utility>

namespace oa::kingdoms::app {
using formats::gui::Kind;

BattleMessage::BattleMessage(
    const AssetStore& store,
    const char* text,
    int32_t form,
    int32_t width,
    int32_t height,
    GameSound* sound,
    std::vector<std::string> beneath
) {
    constexpr int32_t in_battle = 3;
    ui::screens_dialogs::Request request{
        form == ok ? "ok" : "yesno", text, ui::language::active_word()
    };
    request.phase = in_battle;
    if (auto problem = screen_.open(store, request, width, height); !problem.empty())
        throw std::runtime_error(problem);
    input_ = std::make_unique<MenuInput>(screen_, nullptr, sound);
    input_->stand_over(std::move(beneath));
}

std::optional<int32_t> BattleMessage::take(const MenuEvent& event) {
    (void)input_->handle(event);
    if (!input_->closed())
        return std::nullopt;
    return screen_.choice;
}

std::string
BattleMessage::draw(AssetStore& store, present::surface::Frame& frame, PictureCache& cache) const {
    auto shown = screen_.root;
    for (size_t index = 0; index < shown.children.size(); ++index)
        shown.children[index].state = input_->state(index);
    input_->apply_help(shown, input_->help_text());
    if (auto problem = draw_panel(store, shown, frame, cache); !problem.empty())
        return problem;
    return draw_controls(store, shown, frame, cache).problem;
}

void BattleMessage::describe(std::ostream& line, std::string_view verb) const {
    for (const auto& child : screen_.root.children) {
        if (child.kind == Kind::button)
            line << ' ' << child.name.text << '@' << child.x + child.width / 2 << ','
                 << child.y + child.height / 2;
        else if (
            child.name.text == "Message" && child.state >= 0 &&
            static_cast<size_t>(child.state) < child.texts.size()
        )
            line << ' ' << verb << " \"" << child.texts[static_cast<size_t>(child.state)].text.text
                 << '"';
    }
}

std::string_view BattleMessage::button_name(int32_t choice) noexcept {
    return choice == ok ? "OK" : choice == yes ? "Yes" : "No";
}

} // namespace oa::kingdoms::app
