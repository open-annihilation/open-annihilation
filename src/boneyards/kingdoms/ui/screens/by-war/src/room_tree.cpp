// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "room_tree.hpp"

#include <algorithm>
#include <utility>

namespace oa::boneyards::kingdoms_ui_screens_by_war {
namespace {

/// A gathering with this many people is full for a player who named none.
constexpr int32_t kCrowded = 20;

unsigned char lower(char c) {
    return static_cast<unsigned char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
}

} // namespace

bool name_before(std::string_view a, std::string_view b) {
    return std::ranges::lexicographical_compare(a, b, {}, lower, lower);
}

void RoomTree::put(Area area) {
    const auto at = std::ranges::lower_bound(areas_, area.id, {}, &Area::id);
    if (at != areas_.end() && at->id == area.id)
        at->name = std::move(area.name);
    else
        areas_.insert(at, std::move(area));
}

void RoomTree::put(Room room) {
    if (const Room* old = find(room.area, room.id))
        room.hidden = old->hidden;
    remove(room.area, room.id);
    const auto at = std::ranges::upper_bound(rooms_, room.name, name_before, &Room::name);
    rooms_.insert(at, std::move(room));
}

void RoomTree::remove(uint32_t area, uint32_t room) {
    std::erase_if(rooms_, [&](const Room& r) { return r.area == area && r.id == room; });
}

void RoomTree::keep_rooms_of(uint32_t area) {
    std::erase_if(rooms_, [&](const Room& r) { return r.area != area; });
}

Room* RoomTree::find(uint32_t area, uint32_t room) {
    const auto at =
        std::ranges::find_if(rooms_, [&](const Room& r) { return r.area == area && r.id == room; });
    return at == rooms_.end() ? nullptr : &*at;
}

const Room* RoomTree::default_room(uint32_t area) const {
    const Room* best = nullptr;
    for (const Room& room : rooms_) {
        if (room.area != area)
            continue;
        if (room.people < kCrowded)
            return &room;
        if (!best || room.people < best->people)
            best = &room;
    }
    return best;
}

std::vector<TreeRow> RoomTree::rows(uint32_t current, uint32_t opened, bool crusades) const {
    std::vector<TreeRow> list;
    const auto add_rooms = [&](uint32_t area) {
        for (const Room& room : rooms_)
            if (room.area == area && !room.hidden)
                list.push_back({nullptr, &room});
    };
    if (!crusades && std::ranges::find(areas_, current, &Area::id) == areas_.end())
        add_rooms(current);
    for (const Area& area : areas_) {
        list.push_back({&area, nullptr});
        if (area.id == current || area.id == opened)
            add_rooms(area.id);
    }
    return list;
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_war
