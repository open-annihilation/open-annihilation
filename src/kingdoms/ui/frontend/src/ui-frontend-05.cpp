// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The movie player, the blank screen object and its child, a button line on
// a menu, and the gathering-list menus.

#include "oa/kingdoms/ui/frontend.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace oa::kingdoms::ui::frontend::objects {
namespace {

template <typename Function>
Function need(Function function, const char* name) {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

uint8_t* resolve(const ObjectStore& store, oa_ref32 block) {
    return need(store.bytes, "store bytes")(store.context, block);
}

template <typename Field>
Field read_at(const ObjectStore& store, oa_ref32 block, std::size_t offset) {
    Field value{};
    std::memcpy(&value, resolve(store, block) + offset, sizeof value);
    return value;
}

template <typename Field>
void write_at(const ObjectStore& store, oa_ref32 block, std::size_t offset, Field value) {
    std::memcpy(resolve(store, block) + offset, &value, sizeof value);
}

oa_ref32 allocate(const ObjectStore& store, uint32_t bytes) {
    return need(store.allocate, "store allocate")(store.context, bytes);
}

// One vector's block holds the four entries the binders can add.
constexpr uint32_t k_line_block_bytes = static_cast<uint32_t>(k_line_limit) * 4u;

// The vector's begin, end and capacity follow its leading byte at `lead`.
void append_entry(
    const ObjectStore& store, oa_ref32 menu, std::size_t lead, uint32_t entry, const char* list
) {
    const std::size_t begin_at = lead + 4;
    const std::size_t end_at = lead + 8;
    const std::size_t capacity_at = lead + 12;
    oa_ref32 begin = read_at<oa_ref32>(store, menu, begin_at);
    if (begin == 0) {
        begin = allocate(store, k_line_block_bytes);
        if (begin == 0)
            not_implemented(list);
        write_at<oa_ref32>(store, menu, begin_at, begin);
        write_at<oa_ref32>(store, menu, end_at, begin);
        write_at<oa_ref32>(store, menu, capacity_at, begin + k_line_block_bytes);
    }
    const oa_ref32 end = read_at<oa_ref32>(store, menu, end_at);
    const oa_ref32 capacity = read_at<oa_ref32>(store, menu, capacity_at);
    if (end - begin >= capacity - begin)
        not_implemented(list);
    write_at<uint32_t>(store, begin, end - begin, entry);
    write_at<oa_ref32>(store, menu, end_at, end + 4u);
}

oa_ref32 first_entry(const ObjectStore& store, oa_ref32 menu, std::size_t lead) {
    return read_at<oa_ref32>(store, read_at<oa_ref32>(store, menu, lead + 4), 0);
}

ListWidget& widget_of(const GatheringHooks& hooks, oa_ref32 widget) {
    return need(hooks.widget, "list widget")(hooks.context, widget);
}

void keep_people(ListWidget& widget, oa_ref32 row) {
    widget.people_slot = row;
}

void keep_chat(ListWidget& widget, oa_ref32 row) {
    widget.chat_slot = row;
}

void place_menu(
    oa_ref32 menu,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    if (menu == 0)
        return;
    const int width = read_at<int32_t>(store, menu, offsetof(oa::kingdoms::KingdomsWindow, width));
    const int height =
        read_at<int32_t>(store, menu, offsetof(oa::kingdoms::KingdomsWindow, height));
    int x = origin_x;
    int y = origin_y;
    if (x + width >= desk.width)
        x = desk.width - width;
    if (y + height >= desk.height)
        y = desk.height - height;
    need(hooks.place_menu, "place menu")(hooks.context, menu, x, y);
}

oa_ref32
open_menu(const ObjectStore& store, const GatheringHooks& hooks, uint32_t lines, const char* file) {
    const oa_ref32 menu = allocate(store, static_cast<uint32_t>(k_menu_bytes));
    if (menu != 0) {
        need(hooks.construct_menu, "menu base")(hooks.context, menu);
        write_at<uint32_t>(store, menu, offsetof(RightClickMenu, line_count), lines);
    }
    need(hooks.load_menu, "menu file")(hooks.context, menu, file);
    return menu;
}

void menu_one_line(
    const char* file,
    const char* text,
    uint32_t handler,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    const oa_ref32 menu = open_menu(store, hooks, 1, file);
    // A missing menu has nothing to arm. Arming the line would fault.
    if (menu != 0)
        ui_push_button_child(menu, text, handler, hooks.close_menu, store, hooks.buttons);
    place_menu(menu, origin_x, origin_y, desk, store, hooks);
}

void menu_two_lines(
    const char* file,
    const char* first,
    uint32_t first_action,
    const char* second,
    uint32_t second_action,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    const oa_ref32 menu = open_menu(store, hooks, 2, file);
    need(hooks.bind_two, "two menu lines")(
        hooks.context, menu, first, first_action, second, second_action, hooks.close_menu
    );
    place_menu(menu, origin_x, origin_y, desk, store, hooks);
}

void menu_three_lines(
    const char* file,
    const char* first,
    uint32_t first_action,
    const char* second,
    uint32_t second_action,
    const char* third,
    uint32_t third_action,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    const oa_ref32 menu = open_menu(store, hooks, 3, file);
    need(hooks.bind_three, "three menu lines")(
        hooks.context,
        menu,
        first,
        first_action,
        second,
        second_action,
        third,
        third_action,
        hooks.close_menu
    );
    place_menu(menu, origin_x, origin_y, desk, store, hooks);
}

void menu_four_lines(
    const char* file,
    const char* first,
    uint32_t first_action,
    const char* second,
    uint32_t second_action,
    const char* third,
    uint32_t third_action,
    const char* fourth,
    uint32_t fourth_action,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    const oa_ref32 menu = open_menu(store, hooks, 4, file);
    need(hooks.bind_four, "four menu lines")(
        hooks.context,
        menu,
        first,
        first_action,
        second,
        second_action,
        third,
        third_action,
        fourth,
        fourth_action,
        hooks.close_menu
    );
    place_menu(menu, origin_x, origin_y, desk, store, hooks);
}

const char* whisper_label(const PeopleRow& person) {
    if (person.whisper_locked == 0)
        return "Whisper Lock";
    return "Whisper UnLock";
}

const char* mute_label(const PeopleRow& person) {
    if (person.muted == 0)
        return "Mute User";
    return "Un-Mute User";
}

bool offer_invite(const GatheringScreen& screen, const PeopleRow& person) {
    return screen.house_flag != 0 && screen.house_id != 0 && screen.house_id < k_house_limit &&
           person.invite == 0;
}

void remember_people(GatheringScreen& screen, oa_ref32 row, const GatheringHooks& hooks) {
    keep_people(widget_of(hooks, screen.typed_widget), row);
}

void open_people(
    GatheringScreen& screen,
    PeopleRow& person,
    oa_ref32 row,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    screen.people_row = row;
    keep_people(widget_of(hooks, screen.people_widget), row);
    const char* whisper = whisper_label(person);
    const char* mute = mute_label(person);
    if (offer_invite(screen, person)) {
        menu_four_lines(
            "RC4Line.gui",
            "View Profile",
            hooks.view_profile,
            whisper,
            hooks.toggle_whisper,
            mute,
            hooks.toggle_mute,
            "Invite into House",
            hooks.invite_house,
            origin_x,
            origin_y,
            desk,
            store,
            hooks
        );
        return;
    }
    menu_three_lines(
        "RC3Line.gui",
        "View Profile",
        hooks.view_profile,
        whisper,
        hooks.toggle_whisper,
        mute,
        hooks.toggle_mute,
        origin_x,
        origin_y,
        desk,
        store,
        hooks
    );
}

void open_chat(
    GatheringScreen& screen,
    oa_ref32 row,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    screen.chat_row = row;
    keep_chat(widget_of(hooks, screen.chat_widget), row);
    menu_three_lines(
        "RC3Line.gui",
        "View Gathering",
        hooks.view_gathering,
        "Enter Gathering",
        hooks.enter_gathering,
        "Hide Gathering",
        hooks.hide_gathering,
        origin_x,
        origin_y,
        desk,
        store,
        hooks
    );
}

void open_battle_menu(
    BattleRow& battle,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    if (battle.joinable == 1) {
        menu_two_lines(
            "RC2Line.gui",
            "View Battle",
            hooks.view_battle,
            "Join Battle",
            hooks.join_battle,
            origin_x,
            origin_y,
            desk,
            store,
            hooks
        );
        return;
    }
    menu_one_line(
        "RC1Line.gui", "View Battle", hooks.view_battle, origin_x, origin_y, desk, store, hooks
    );
}

void open_battle(
    GatheringScreen& screen,
    BattleRow& battle,
    oa_ref32 row,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    screen.battle_row = row;
    keep_people(widget_of(hooks, screen.battle_widget), row);
    open_battle_menu(battle, origin_x, origin_y, desk, store, hooks);
}

void open_darien(
    int origin_x, int origin_y, DeskSize desk, const ObjectStore& store, const GatheringHooks& hooks
) {
    menu_one_line(
        "RC1Line.gui", "Darien Crusades", hooks.darien, origin_x, origin_y, desk, store, hooks
    );
}

void open_status(
    GatheringScreen& screen,
    PeopleRow& person,
    oa_ref32 row,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    const auto index = person.status - 1;
    if (static_cast<uint32_t>(index) > 5u)
        return;
    if (index == 0) {
        remember_people(screen, row, hooks);
        menu_three_lines(
            "RC3Line.gui",
            "View Profile",
            hooks.view_profile,
            "Go to",
            hooks.go_to,
            "Page Person",
            hooks.page_person,
            origin_x,
            origin_y,
            desk,
            store,
            hooks
        );
        return;
    }
    if (index == 1 || index == 2) {
        remember_people(screen, row, hooks);
        menu_two_lines(
            "RC2Line.gui",
            "Find Battle",
            hooks.find_battle,
            "Page Person",
            hooks.page_person,
            origin_x,
            origin_y,
            desk,
            store,
            hooks
        );
        return;
    }
    if (index == 3) {
        remember_people(screen, row, hooks);
        menu_one_line(
            "RC1Line.gui",
            "Go to Server",
            hooks.go_to_server,
            origin_x,
            origin_y,
            desk,
            store,
            hooks
        );
        return;
    }
    if (index == 4)
        return;
    remember_people(screen, row, hooks);
    menu_two_lines(
        "RC2Line.gui",
        "View Profile",
        hooks.view_profile,
        "Page",
        hooks.page_person,
        origin_x,
        origin_y,
        desk,
        store,
        hooks
    );
}

void open_typed_person(
    GatheringScreen& screen,
    PeopleRow& person,
    oa_ref32 row,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    screen.people_row = row;
    const int listed = static_cast<int>((person.flags >> 13) & 1u);
    if (listed == 0) {
        if (screen.house_flag == 0) {
            open_status(screen, person, row, origin_x, origin_y, desk, store, hooks);
            return;
        }
        screen.people_row = 0;
        keep_people(widget_of(hooks, screen.typed_widget), 0);
        return;
    }
    if (screen.house_flag != 0) {
        open_status(screen, person, row, origin_x, origin_y, desk, store, hooks);
        return;
    }
    if (person.status == 5 || person.status == 0)
        return;
    open_darien(origin_x, origin_y, desk, store, hooks);
}

void open_typed_battle(
    GatheringScreen& screen,
    BattleRow& battle,
    oa_ref32 row,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    screen.battle_row = row;
    keep_people(widget_of(hooks, screen.typed_widget), row);
    const int special = battle.code == 5 ? 1 : 0;
    if (special == 0) {
        if (screen.house_flag == 0) {
            open_battle_menu(battle, origin_x, origin_y, desk, store, hooks);
            return;
        }
        screen.battle_row = 0;
        keep_people(widget_of(hooks, screen.typed_widget), 0);
        return;
    }
    if (screen.house_flag != 0) {
        open_battle_menu(battle, origin_x, origin_y, desk, store, hooks);
        return;
    }
    open_darien(origin_x, origin_y, desk, store, hooks);
}

void open_typed(
    GatheringScreen& screen,
    const GatheringRow& row,
    int origin_x,
    int origin_y,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    const int people =
        need(hooks.row_matches, "row type")(hooks.context, row.reference, "BYPeopleListItem") &
        0xff;
    if (people != 0) {
        open_typed_person(
            screen,
            *static_cast<PeopleRow*>(row.record),
            row.reference,
            origin_x,
            origin_y,
            desk,
            store,
            hooks
        );
        return;
    }
    const int battle =
        need(hooks.row_matches, "row type")(hooks.context, row.reference, "BYBattleListItem") &
        0xff;
    if (battle == 0)
        return;
    open_typed_battle(
        screen,
        *static_cast<BattleRow*>(row.record),
        row.reference,
        origin_x,
        origin_y,
        desk,
        store,
        hooks
    );
}

// An empty list: a leading byte, a node linked to itself both ways, and a
// count of 0. A missing list block gives 0.
oa_ref32 make_empty_list(const ObjectStore& store) {
    const oa_ref32 list = allocate(store, sizeof(BlankList));
    if (list == 0)
        return 0;
    // The leading byte is not read.
    write_at<uint8_t>(store, list, offsetof(BlankList, lead), 0);
    const oa_ref32 node = allocate(store, sizeof(BlankListNode));
    if (node == 0)
        not_implemented("blank list");
    write_at<oa_ref32>(store, node, offsetof(BlankListNode, next), node);
    write_at<oa_ref32>(store, node, offsetof(BlankListNode, previous), node);
    write_at<oa_ref32>(store, list, offsetof(BlankList, node), node);
    write_at<int32_t>(store, list, offsetof(BlankList, count), 0);
    return list;
}

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

oa::kingdoms::KingdomsMoviePlayer* ui_init_movie_player(
    oa::kingdoms::KingdomsMoviePlayer& player, uint32_t audio_driver, const MoviePlayerHooks& hooks
) {
    player.bink = 0;
    player.pixels = 0;
    player.locked = 0;
    player.surface = 0;
    player.spare = 0;
    player.result = -1;
    need(hooks.set_sound, "movie sound system")(hooks.context, hooks.miles_opener, audio_driver);
    return &player;
}

void ui_alloc_child_once(BlankObject& object, const ObjectStore& store) {
    if (object.child != 0)
        return;
    const oa_ref32 block = allocate(store, sizeof(BlankChild));
    if (block == 0) {
        object.child = 0;
        return;
    }
    write_at<BlankChild>(store, block, 0, BlankChild{});
    object.child = block;
}

BlankObject* ui_init_blank_object(BlankObject& object, const ObjectStore& store) {
    // The leading byte is not read.
    object.vector_lead = 0;
    object.vector_begin = 0;
    object.vector_end = 0;
    object.vector_capacity = 0;
    object.tail_lead = 0;
    object.tail_begin = 0;
    object.tail_end = 0;
    object.tail_capacity = 0;
    object.after_choice = 0;
    object.child = 0;
    object.cleared[0] = 0;
    object.cleared[1] = 0;
    object.cleared[2] = 0;
    object.cleared[3] = 0;
    object.cleared[4] = 0;
    object.cleared[5] = 0;
    object.cleared[6] = 0;
    object.after_child = 0;
    object.cleared_after_child = 0;
    object.cleared_after_child_next = 0;
    object.after_cleared_pair = 0;
    object.mid_cleared = 0;
    object.before_tail = 0;
    object.before_vector = 0;
    object.before_choice = 0;
    object.choice = -1;
    object.list = make_empty_list(store);
    ui_alloc_child_once(object, store);
    return &object;
}

void ui_push_button_child(
    oa_ref32 menu,
    const char* label,
    uint32_t handler,
    uint32_t close_command,
    const ObjectStore& store,
    const ButtonMenuHooks& hooks
) {
    write_at<uint32_t>(store, menu, offsetof(RightClickMenu, line_count), 1);
    char text[32];
    std::snprintf(text, sizeof text, "%d", 1);
    const oa_ref32 child =
        need(hooks.find_button, "find button")(hooks.context, menu, text, "Button");
    append_entry(store, menu, offsetof(RightClickMenu, button_lead), child, "button children");
    const oa_ref32 first = first_entry(store, menu, offsetof(RightClickMenu, button_lead));
    need(hooks.set_pair, "button pair")(hooks.context, first, 1, -1);
    need(hooks.set_pair, "button pair")(hooks.context, first, 2, -1);
    need(hooks.set_colour, "button colour")(hooks.context, first, 0, 0, 0, 255);
    need(hooks.label_child, "button label")(hooks.context, first, label, 0);
    append_entry(
        store, menu, offsetof(RightClickMenu, command_lead), handler, "menu line handlers"
    );
    write_at<uint32_t>(store, menu, offsetof(RightClickMenu, close_command), close_command);
}

void ui_fill_boneyards_lists(
    GatheringScreen& screen,
    int origin_x,
    int origin_y,
    int kind,
    const GatheringRow& row,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
) {
    const auto index = static_cast<uint32_t>(kind - 1);
    if (index > 3u)
        return;
    if (index == 0) {
        if (row.kind != ListRowKind::people)
            not_implemented("people list row");
        open_people(
            screen,
            *static_cast<PeopleRow*>(row.record),
            row.reference,
            origin_x,
            origin_y,
            desk,
            store,
            hooks
        );
        return;
    }
    if (index == 1) {
        const oa_ref32 chat = row.kind == ListRowKind::chat ? row.reference : 0;
        open_chat(screen, chat, origin_x, origin_y, desk, store, hooks);
        return;
    }
    if (index == 2) {
        if (row.kind != ListRowKind::battle)
            not_implemented("battle list row");
        open_battle(
            screen,
            *static_cast<BattleRow*>(row.record),
            row.reference,
            origin_x,
            origin_y,
            desk,
            store,
            hooks
        );
        return;
    }
    open_typed(screen, row, origin_x, origin_y, desk, store, hooks);
}

} // namespace oa::kingdoms::ui::frontend::objects
