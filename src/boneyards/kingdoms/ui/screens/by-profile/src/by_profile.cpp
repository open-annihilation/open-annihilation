// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the profile dialogues show, what their buttons send and what the player
// is told. The first three wait for the player's profile: an edit that has not
// been filled yet, or that changes nothing, closes without sending. The choice
// of a side is given the player's place by whoever opens it.

#include "oa/boneyards/kingdoms_ui_screens_by_profile.hpp"

#include "oa/base/text.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/screens/profile.hpp"
#include "oa/boneyards/shown_text.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <utility>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_profile {
namespace {

using oa::formats::gui::Widget;
namespace shown = oa::kingdoms::ui::screens_multiplayer;
using oa::kingdoms::ui::gui::panel::choose_radio;
using oa::kingdoms::ui::gui::panel::find;
using oa::kingdoms::ui::gui::panel::hide;
using oa::kingdoms::ui::gui::panel::set_face;
using oa::kingdoms::ui::gui::panel::typed;

constexpr std::string_view kViewScreen = "byviewprofiledialogue";
constexpr std::string_view kEditScreen = "byprofileeditdialogue";
constexpr std::string_view kRegistrationScreen = "byeditregistrationdialogue";
constexpr std::string_view kSideScreen = "byeditaffiliationdialogue";
constexpr std::string_view kPasswordEntry = "ChangePassword";
constexpr std::string_view kAffiliation = "EditAffiliation";
constexpr std::string_view kSlider = "HTMLSlider";
/// The contact line and the biography hold this many characters.
constexpr std::size_t kProfileCharacters = 255;
constexpr int32_t kChecked = 4;
constexpr int32_t kUnchecked = 3;
/// A button's faces: greyed and refusing a press, and ready for one.
constexpr int32_t kDisabled = 0;
constexpr int32_t kPressed = 1;
constexpr int32_t kReady = 2;

constexpr int32_t kHonour = 1;
constexpr int32_t kTerror = 2;
/// The lowest rank a change of side takes one away from.
constexpr int32_t kRankToLose = 2;
constexpr const char* kRankCost =
    "Changing affiliations will cost you a rank. Press Ok to continue.";

/// What a member of a house who wants another affiliation reads, one after
/// the other. The last is all the game does about leaving a house.
constexpr const char* kHouseMember =
    "You are currently a member of a house. You may not change your affiliation while you are a "
    "house member. To resign from your house press ok.";
constexpr const char* kLeaveHouse = "You are about to leave your House. Press Ok to confirm.";
constexpr const char* kLeaveUnfinished =
    "Congrats, you got this far. But, sorry this part isn't done yet. Don't feel bad, go talk to "
    "Jeff - He'll buy you some coffee";

void fill_entry(Widget& panel, std::string_view name, const std::string& text) {
    if (Widget* control = find(panel, name)) {
        control->edit_text = {static_cast<int32_t>(text.size()), text};
        if (control->kind == oa::formats::gui::Kind::edit_box) {
            control->first_row = 0;
            control->caret = control->edit_text.length;
        }
    }
}

/// An edit dialogue's fields as the server last gave them.
struct Loaded {
    std::string contact{};
    std::string biography{};
    std::string email{};
    bool ignores_pages{};
    Standing standing{};
};

/// The choice of a side while its dialogue is open.
struct SideChoice {
    Standing standing{};
    SideChanged changed{};
    void* context{};
    int32_t wanted{}; ///< the side Ok was pressed on
};

} // namespace

struct ProfileDialogues::State {
    std::optional<BoneyardsService> service{};
    std::optional<uint32_t> player{};
    std::vector<std::string_view> open{};
    std::vector<shown::DialogueNotice> notices{};
    /// What agree() goes on from: the question or warning given last.
    const char* asked{};
    SideChoice side{};

    /// The page in the view dialogue; a profile's while its file is empty.
    PageRequest viewed{};
    /// Fields for the viewed page have come and are not shown yet.
    bool view_arrived{};
    ProfilePage page{};

    /// The answers the edit dialogues wait for. An empty one has not come.
    std::optional<Loaded> edit{}, registration{};
    bool edit_arrived{}, registration_arrived{};

    static State& self(void* context) { return *static_cast<State*>(context); }

    [[nodiscard]] bool is_open(std::string_view screen) const {
        return std::ranges::find(open, screen) != open.end();
    }

    void close(std::string_view screen) { std::erase(open, screen); }

    [[nodiscard]] bool views_profile() const { return is_open(kViewScreen) && viewed.file.empty(); }

    /// Opens the view dialogue on a profile, or on the page asked for.
    bool open_view(PageRequest request) {
        if (!service || !player)
            return false;
        const bool profile = request.file.empty();
        viewed = std::move(request);
        page.set_file(profile ? kProfilePage : viewed.file);
        page.set_pictures(profile ? nullptr : viewed.pictures);
        view_arrived = false;
        show(kViewScreen);
        return true;
    }

    /// Shows the page asked for, from its top, with the fields it has now.
    void load_page(const oa::AssetStore& files) {
        if (viewed.complete != nullptr)
            viewed.complete(files, viewed.fields);
        page.load(files, viewed.fields);
    }

    /// Writes the view dialogue's title.
    static void write_heading(Widget& panel, std::string_view title) {
        Widget* name = find(panel, "PlayerName");
        if (name == nullptr || name->state < 0)
            return;
        const auto face = static_cast<std::size_t>(name->state);
        if (name->texts.size() <= face)
            name->texts.resize(face + 1);
        name->texts[face].text = {static_cast<int32_t>(title.size()), std::string(title)};
    }

    /// Puts a dialogue over the others, or starts it again.
    void show(std::string_view screen) {
        close(screen);
        open.push_back(screen);
    }

    void tell(const char* text) { notices.push_back({worded(text), false}); }

    void ask_about_house(const char* text) {
        asked = text;
        notices.push_back({worded(text), true});
    }

    /// Opens the choice of a side.
    void open_sides(const SideChoice& choice) {
        side = choice;
        show(kSideScreen);
    }

    /// Asks for the side chosen, once the player knows what it costs.
    void save_side(Widget& panel) {
        set_face(panel, "Ok", kDisabled);
        const Widget* honour = find(panel, "Honor");
        side.wanted = honour != nullptr && honour->state == kPressed ? kHonour : kTerror;
        if (side.wanted == side.standing.side)
            close(kSideScreen);
        else if (side.standing.side == 0 || side.standing.rank < kRankToLose)
            send_side();
        else {
            asked = kRankCost;
            notices.push_back({.text = worded(kRankCost), .goes_on = true});
        }
    }

    void send_side() {
        const ServiceResult sent = service->set_affiliation(service->user, side.wanted);
        // A request that could not be sent is refused as the server would.
        if (sent != ServiceResult::pending && sent != ServiceResult::ok)
            settle_side(false);
    }

    /// Closes the choice of a side with what became of it.
    void settle_side(bool done) {
        tell(
            done ? "Affiliation changed successfully."
                 : "Affiliation could not be changed.\nTry again later."
        );
        close(kSideScreen);
        if (done && side.changed != nullptr)
            side.changed(side.context, side.wanted);
    }

    /// Opens the registration over the profile it was chosen from.
    void open_registration() {
        registration.reset();
        registration_arrived = false;
        show(kRegistrationScreen);
        service->request_profile(
            service->user,
            *player,
            [](void* context, bool, const screens::ProfileFields* reply) {
                State& s = self(context);
                if (!s.is_open(kRegistrationScreen))
                    return;
                Loaded loaded;
                read_profile_field(
                    const_cast<screens::ProfileFields*>(reply), "EMAIL", loaded.email
                );
                s.registration = std::move(loaded);
                s.registration_arrived = true;
            },
            nullptr,
            this
        );
    }

    /// Sends a change; the answer closes its dialogue and tells the player.
    void submit(const ProfileEdits& edits, ProfileUpdatedCallback updated) {
        const ServiceResult sent =
            service->submit_profile(service->user, *player, &edits, updated, this);
        // A change that could not be sent is refused as the server would.
        if (sent != ServiceResult::pending && sent != ServiceResult::ok)
            updated(this, false);
    }

    void save_profile(Widget& panel) {
        if (!edit) {
            close(kEditScreen);
            return;
        }
        const std::string contact = typed(panel, "EMail");
        const std::string biography = typed(panel, "Biography");
        const Widget* pages = find(panel, "PagesOkay");
        const bool ignores_pages = pages != nullptr && pages->state == kChecked;
        if (contact == edit->contact && biography == edit->biography &&
            ignores_pages == edit->ignores_pages) {
            close(kEditScreen);
            return;
        }
        set_face(panel, "Okay", kDisabled);
        ProfileEdits edits{};
        if (!biography.empty())
            screens::add_profile_edit(&edits, "BIOBOX", biography.c_str());
        if (!contact.empty())
            screens::add_profile_edit(&edits, "CONTACTINFO", contact.c_str());
        screens::add_profile_edit(&edits, "PAGEIGNORE", ignores_pages ? "Yes" : "No");
        submit(edits, [](void* context, bool ok) {
            State& s = self(context);
            s.tell(
                ok ? "Profile updated successfully."
                   : "Profile could not be updated.\nTry again later."
            );
            s.close(kEditScreen);
        });
    }

    void save_registration(Widget& panel) {
        const std::string password = typed(panel, kPasswordEntry);
        const std::string email = typed(panel, "ChangeEmail");
        if (!registration || (email == registration->email && password.empty())) {
            close(kRegistrationScreen);
            return;
        }
        set_face(panel, "Okay", kDisabled);
        ProfileEdits edits{};
        if (!password.empty())
            screens::add_profile_edit(&edits, "PASSWORD", password.c_str());
        if (!email.empty())
            screens::add_profile_edit(&edits, "EMAIL", email.c_str());
        submit(edits, [](void* context, bool ok) {
            State& s = self(context);
            s.tell(
                ok ? "Registration updated successfully."
                   : "Registration could not be updated.\nTry again later."
            );
            s.close(kRegistrationScreen);
        });
    }
};

Standing read_standing(const screens::ProfileFields& fields) {
    auto* profile = const_cast<screens::ProfileFields*>(&fields);
    const auto number = [&](const char* key, int32_t absent) {
        std::string text;
        read_profile_field(profile, key, text);
        return text.empty() ? absent : std::atoi(text.c_str());
    };
    Standing standing;
    standing.side = number("CRUSADES_ALLEGIANCE", standing.side);
    standing.rank = number("CRUSADES_RANK", standing.rank);
    if (uint32_t house = 0; fields.get_uint(fields.user, "TEAM_ID", &house))
        standing.house = house;
    return standing;
}

ProfileDialogues::ProfileDialogues() : state_(std::make_unique<State>()) {
}

ProfileDialogues::~ProfileDialogues() = default;

void ProfileDialogues::set_font_folder(std::string folder) {
    state_->page.set_font_folder(std::move(folder));
}

void ProfileDialogues::bind(const BoneyardsService* service) {
    State& s = *state_;
    s.open.clear();
    s.notices.clear();
    s.player.reset();
    s.service.reset();
    if (service != nullptr)
        s.service = *service;
}

void ProfileDialogues::set_player(uint32_t user_id) {
    state_->player = user_id;
}

bool ProfileDialogues::view(uint32_t user_id) {
    State& s = *state_;
    if (!s.open_view({}))
        return false;
    s.service->request_profile(
        s.service->user,
        user_id,
        [](void* context, bool, const screens::ProfileFields* reply) {
            State& owner = State::self(context);
            if (!owner.views_profile())
                return;
            add_profile_fields(*reply, owner.viewed.fields);
            owner.view_arrived = true;
        },
        [](void* context,
           int32_t ladder_id,
           int32_t ladder_subid,
           const screens::ProfileFields* reply) {
            State& owner = State::self(context);
            if (owner.views_profile())
                add_ladder_fields(
                    ladder_id,
                    ladder_subid,
                    read_profile_field,
                    const_cast<screens::ProfileFields*>(reply),
                    owner.viewed.fields
                );
        },
        &s
    );
    return true;
}

bool ProfileDialogues::view_page(PageRequest request) {
    return !request.file.empty() && state_->open_view(std::move(request));
}

void ProfileDialogues::add_page_fields(const PageFields& fields) {
    State& s = *state_;
    if (fields.empty() || !s.is_open(kViewScreen) || s.views_profile())
        return;
    for (const auto& [key, text] : fields)
        s.viewed.fields[key] = text;
    s.view_arrived = true;
}

bool ProfileDialogues::edit() {
    State& s = *state_;
    if (!s.service || !s.player)
        return false;
    s.edit.reset();
    s.edit_arrived = false;
    s.show(kEditScreen);
    s.service->request_profile(
        s.service->user,
        *s.player,
        [](void* context, bool, const screens::ProfileFields* reply) {
            State& owner = State::self(context);
            if (!owner.is_open(kEditScreen))
                return;
            auto* fields = const_cast<screens::ProfileFields*>(reply);
            Loaded loaded;
            read_profile_field(fields, "CONTACTINFO", loaded.contact);
            read_profile_field(fields, "BIOBOX", loaded.biography);
            std::string ignores;
            read_profile_field(fields, "PAGEIGNORE", ignores);
            loaded.ignores_pages = oa::base::text::iequals(ignores, "yes");
            loaded.standing = read_standing(*reply);
            owner.edit = std::move(loaded);
            owner.edit_arrived = true;
        },
        nullptr,
        &s
    );
    return true;
}

bool ProfileDialogues::choose_side(const Standing& standing, SideChanged changed, void* context) {
    if (!state_->service || !state_->player)
        return false;
    state_->open_sides({standing, changed, context});
    return true;
}

void ProfileDialogues::take(const ServiceAnswer& reply) {
    if (reply.command != "set_affiliation_conf" || !state_->is_open(kSideScreen))
        return;
    const std::string* result = reply.text("result");
    state_->settle_side(result != nullptr && *result == "0");
}

std::string_view ProfileDialogues::screen() const {
    return state_->open.empty() ? std::string_view{} : state_->open.back();
}

void ProfileDialogues::opened(Widget& panel, const oa::AssetStore& files) {
    if (screen() == kViewScreen) {
        if (!state_->views_profile())
            State::write_heading(panel, worded(state_->viewed.heading));
        state_->load_page(files);
        return;
    }
    if (screen() == kSideScreen)
        choose_radio(panel, "Honor");
    if (screen() != kEditScreen)
        return;
    constexpr int32_t biography_inset = 5;
    if (Widget* biography = find(panel, "Biography"))
        biography->inset = biography_inset;
    // The filter is not offered: its box is hidden and its choice is not sent.
    hide(panel, "ObscenityFilter");
    hide(panel, "StaticObsFilter");
    set_face(panel, kAffiliation, kDisabled);
}

bool ProfileDialogues::refresh(Widget& panel, const oa::AssetStore& files) {
    State& s = *state_;
    if (screen() == kViewScreen) {
        if (!std::exchange(s.view_arrived, false))
            return false;
        if (s.views_profile()) {
            const PageFields& fields = s.viewed.fields;
            const auto login = fields.find("LOGINNAME");
            State::write_heading(
                panel,
                worded(
                    "{player}'s Profile",
                    {{"{player}", login != fields.end() ? login->second : std::string{}}}
                )
            );
        }
        s.load_page(files);
        return true;
    }
    if (screen() == kEditScreen && std::exchange(s.edit_arrived, false)) {
        fill_entry(panel, "EMail", s.edit->contact);
        fill_entry(panel, "Biography", s.edit->biography);
        if (Widget* pages = find(panel, "PagesOkay"))
            pages->state = s.edit->ignores_pages ? kChecked : kUnchecked;
        set_face(panel, kAffiliation, kReady);
        return true;
    }
    if (screen() == kRegistrationScreen && std::exchange(s.registration_arrived, false)) {
        fill_entry(panel, "ChangeEmail", s.registration->email);
        return true;
    }
    return false;
}

void ProfileDialogues::press(Widget& panel, std::string_view control) {
    State& s = *state_;
    if (const Widget* pressed = find(panel, control);
        pressed != nullptr && pressed->kind == oa::formats::gui::Kind::button &&
        pressed->state == kDisabled)
        return;
    if (control == "Cancel")
        dismiss();
    else if (control == "EditReg" && screen() == kEditScreen)
        s.open_registration();
    else if (control == kAffiliation && s.edit && s.edit->standing.house.value_or(0) != 0)
        s.ask_about_house(kHouseMember);
    else if (control == kAffiliation && s.edit)
        s.open_sides(
            {s.edit->standing,
             [](void* context, int32_t side) {
                 if (auto& edit = State::self(context).edit)
                     edit->standing.side = side;
             },
             &s}
        );
    else if (control == "Ok" && screen() == kSideScreen)
        s.save_side(panel);
    else if (control != "Okay")
        return;
    else if (screen() == kViewScreen)
        dismiss();
    else if (screen() == kEditScreen)
        s.save_profile(panel);
    else if (screen() == kRegistrationScreen)
        s.save_registration(panel);
}

void ProfileDialogues::dismiss() {
    if (!state_->open.empty())
        state_->open.pop_back();
}

shown::DialogueNotice ProfileDialogues::take_notice() {
    auto& notices = state_->notices;
    if (notices.empty())
        return {};
    shown::DialogueNotice notice = std::move(notices.front());
    notices.erase(notices.begin());
    return notice;
}

void ProfileDialogues::agree() {
    State& s = *state_;
    if (s.asked == kHouseMember)
        s.ask_about_house(kLeaveHouse);
    else if (s.asked == kLeaveHouse)
        s.tell(kLeaveUnfinished);
    else if (s.asked == kRankCost && s.is_open(kSideScreen))
        s.send_side();
}

bool ProfileDialogues::holds(std::string_view screen) const {
    const bool own = screen == kViewScreen || screen == kEditScreen ||
                     screen == kRegistrationScreen || screen == kSideScreen;
    return !own || state_->is_open(screen);
}

std::size_t ProfileDialogues::text_limit(std::string_view control) const {
    // The registration's entries hold whatever one change can carry.
    return control == "EMail" || control == "Biography" ? kProfileCharacters
                                                        : kProfileEditValueCapacity - 1;
}

bool ProfileDialogues::masked(std::string_view control) const {
    return control == kPasswordEntry;
}

std::span<const shown::DialoguePicture> ProfileDialogues::pictures() const {
    if (screen() != kViewScreen)
        return {};
    return state_->page.pictures();
}

shown::DialogueScroll ProfileDialogues::scroll() const {
    if (screen() != kViewScreen)
        return {};
    return {kSlider, state_->page.last(), state_->page.position()};
}

void ProfileDialogues::scroll_to(int32_t position) {
    state_->page.scroll_to(position);
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_profile
