// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission tag table registration. Ordering, lookup and dropping the live
// count are oa::ui::label_table, over the caller's record. The blocks below
// are 3.1c's. The table holds up to 256 records.
#include "oa/ui/console/unit_tags.hpp"

#include "oa/ui/label_table/table.hpp"

#include <iterator>

namespace oa::ui::console {
namespace label_table = oa::ui::label_table;

namespace {

// The four static registration blocks, each in 3.1c's record order.
// The unnamed Ready record, which sorts first.
const MissionTagRecord kReadyRecords[] = {
    {"Ready", 0x00000000, {0x0f, 0x00, 0x00, 0x00, 0x00}, ""},
};
// Ground-unit missions.
const MissionTagRecord kGroundRecords[] = {
    {"Standby", 0x00000010, {0x0f, 0x00, 0x00, 0x02, 0x00}, "Standby"},
    {"Standby", 0x00000010, {0x0f, 0x00, 0x00, 0x02, 0x01}, "Standby_Mine"},
    {"Moving", 0x00000012, {0x0e, 0x02, 0x04, 0x00, 0x00}, "Move_Ground"},
    {"Guarding", 0x00000012, {0x05, 0x00, 0x02, 0x00, 0x00}, "Follow_Ground"},
    {"Suppressing fire", 0x00000008, {0x01, 0x10, 0x04, 0x00, 0x00}, "Suppress"},
    {"Attacking", 0x00000008, {0x01, 0x80, 0x02, 0x00, 0x00}, "Attack_Chase"},
    {"Attacking", 0x00000008, {0x01, 0x00, 0x06, 0x00, 0x00}, "Attack_Kamikaze"},
    {"Annihilating", 0x00000008, {0x01, 0x80, 0x06, 0x00, 0x00}, "AttackSpecial"},
    {"Parking", 0x00000000, {0x0e, 0x00, 0x00, 0x00, 0x00}, "Park"},
    {"Patrolling", 0x00000012, {0x07, 0x12, 0x04, 0x00, 0x00}, "Patrol"},
    {"Loading", 0x00000008, {0x0c, 0x00, 0x02, 0x00, 0x00}, "Ground_Pickup"},
    {"Unloading", 0x00000008, {0x0d, 0x00, 0x04, 0x00, 0x00}, "Ground_Unload"},
    {"Teleporting", 0x00000008, {0x09, 0x00, 0x06, 0x00, 0x00}, "Teleport"},
    {kNanolathingStatus, 0x00000013, {0x00, 0x08, 0x05, 0x10, 0x00}, "MobileBuild"},
    {kNanolathingStatus, 0x00000018, {0x06, 0x08, 0x02, 0x10, 0x00}, "HelpBuild"},
    {"Repair patrol", 0x00000012, {0x07, 0x12, 0x04, 0x00, 0x00}, "RepairPatrol"},
    {"Repairing", 0x00000012, {0x06, 0x00, 0x02, 0x10, 0x00}, "RepairUnit"},
    {"Capturing", 0x00000008, {0x04, 0x00, 0x02, 0x00, 0x00}, "Capture"},
    {"Resurrecting", 0x00000012, {0x0b, 0x00, 0x02, 0x00, 0x00}, "Resurrect"},
    {"Reclaiming", 0x00000012, {0x0b, 0x00, 0x08, 0x10, 0x00}, "Reclaim"},
    {"Reclaiming", 0x00000012, {0x0b, 0x00, 0x02, 0x10, 0x00}, "ReclaimUnit"},
    {"Repairing", 0x00000018, {0x06, 0x00, 0x02, 0x00, 0x00}, "RepairUnitNoMove"},
};
// Aircraft missions.
const MissionTagRecord kAirRecords[] = {
    {"Standby", 0x00000000, {0x0f, 0x00, 0x00, 0x02, 0x00}, "VTOL_Standby"},
    {"Moving", 0x00000002, {0x0e, 0x02, 0x04, 0x00, 0x00}, "VTOL_Move"},
    {"Landing", 0x00000008, {0x0e, 0x00, 0x06, 0x00, 0x00}, "VTOL_Landing"},
    {"Loading", 0x00000008, {0x08, 0x00, 0x02, 0x00, 0x00}, "VTOL_Pickup"},
    {"Unloading", 0x00000008, {0x09, 0x00, 0x04, 0x00, 0x00}, "VTOL_Unload"},
    {"Guarding", 0x00000002, {0x05, 0x00, 0x02, 0x00, 0x00}, "VTOL_Follow"},
    {"Patrolling", 0x00000002, {0x07, 0x12, 0x04, 0x00, 0x00}, "VTOL_Patrol"},
    {"Airstrike", 0x00000008, {0x02, 0x00, 0x06, 0x00, 0x00}, "AirStrike"},
    {"Engaging target", 0x00000008, {0x01, 0x00, 0x02, 0x00, 0x00}, "AirToAir"},
    {"Engaging target", 0x00000008, {0x01, 0x00, 0x02, 0x00, 0x00}, "AirToGround"},
    {"Engaging target", 0x00000008, {0x01, 0x00, 0x02, 0x00, 0x00}, "AirToGroundHover"},
    {kNanolathingStatus, 0x00000003, {0x00, 0x08, 0x05, 0x10, 0x00}, "VTOL_MobileBuild"},
    {kNanolathingStatus, 0x00000008, {0x06, 0x08, 0x02, 0x10, 0x00}, "VTOL_HelpBuild"},
    {"Repair patrol", 0x00000002, {0x07, 0x12, 0x04, 0x00, 0x00}, "VTOL_RepairPatrol"},
    {"Repairing", 0x00000002, {0x06, 0x00, 0x02, 0x10, 0x00}, "VTOL_RepairUnit"},
    {"Reclaiming", 0x00000002, {0x0b, 0x00, 0x08, 0x10, 0x00}, "VTOL_Reclaim"},
    {"Reclaiming", 0x00000002, {0x0b, 0x00, 0x02, 0x10, 0x00}, "VTOL_ReclaimUnit"},
    {"Evading", 0x00000000, {0x13, 0x00, 0x00, 0x00, 0x00}, "VTOL_Evade"},
    {"Seeking to attack", 0x00000000, {0x13, 0x00, 0x06, 0x00, 0x00}, "VTOL_SeekAttack"},
    {"Seeking to guard", 0x00000000, {0x13, 0x00, 0x06, 0x00, 0x00}, "VTOL_SeekGuard"},
    {"Under repair", 0x00000000, {0x13, 0x00, 0x02, 0x00, 0x00}, "VTOL_GetRepaired"},
    {"Seeking to land", 0x00000000, {0x13, 0x00, 0x04, 0x00, 0x00}, "VTOL_LandIfCan"},
};
// Orders and unit states shared by every unit.
const MissionTagRecord kCommandRecords[] = {
    {"Stopping", 0x00000000, {0x13, 0x00, 0x00, 0x00, 0x00}, "Stop"},
    {"Attacking", 0x00000008, {0x01, 0x80, 0x02, 0x00, 0x00}, "Attack_NoMove"},
    {"Activate", 0x00000000, {0x13, 0x60, 0x00, 0x01, 0x00}, "Activate"},
    {"Deactivate", 0x00000000, {0x13, 0x60, 0x00, 0x01, 0x00}, "Deactivate"},
    {"Cloaking", 0x00000000, {0x13, 0x60, 0x00, 0x01, 0x00}, "Cloak_On"},
    {"Decloaking", 0x00000000, {0x13, 0x60, 0x00, 0x01, 0x00}, "Cloak_Off"},
    {"Acknowledged", 0x00000000, {0x13, 0x60, 0x00, 0x01, 0x00}, "Standing_MoveOrder"},
    {"Acknowledged", 0x00000000, {0x13, 0x60, 0x00, 0x01, 0x00}, "Standing_FireOrder"},
    {kNanolathingStatus, 0x00000000, {0x13, 0x0c, 0x01, 0x10, 0x00}, "BuildingBuild"},
    {kNanolathingStatus, 0x00000000, {0x13, 0x40, 0x01, 0x0c, 0x00}, "BuildWeapon"},
    {"SELF DESTRUCT ENGAGED", 0x00000000, {0x13, 0x40, 0x00, 0x04, 0x00}, "SelfDestruct"},
    {"SELF DESTRUCT ENGAGED", 0x00000000, {0x13, 0x00, 0x00, 0x00, 0x00}, "SelfDestructFG"},
    {kParalyzedStatus, 0x00000000, {0x13, 0x24, 0x00, 0x00, 0x00}, "Paralyze"},
    {"Under construction", 0x00000000, {0x13, 0x24, 0x02, 0x00, 0x00}, "GetBuilt"},
    {"Being transported", 0x00000000, {0x13, 0x24, 0x00, 0x00, 0x00}, "BeCarried"},
    {"Unit is available", 0x00000000, {0x13, 0x04, 0x00, 0x00, 0x00}, "MakeSelectable"},
    {"Waiting", 0x00000000, {0x13, 0x04, 0x00, 0x00, 0x00}, "Wait"},
    {"Waiting for attack", 0x00000000, {0x13, 0x04, 0x02, 0x00, 0x00}, "WaitForAttack"},
    {"Attacking", 0x00000000, {0x13, 0x04, 0x00, 0x00, 0x00}, "AttackUType"},
    {"Ready", 0x00000000, {0x13, 0x20, 0x00, 0x00, 0x00}, "Guard_NoMove"},
    {"Repairing", 0x00000000, {0x13, 0x04, 0x02, 0x00, 0x01}, "SelfRepair"},
    {"Ready with orders", 0x00000002, {0x0e, 0x00, 0x04, 0x00, 0x00}, "QMove"},
    {"Ready with orders", 0x00000002, {0x07, 0x00, 0x04, 0x00, 0x00}, "QPatrol"},
};

} // namespace

bool mission_tag_less(const MissionTagRecord& a, const MissionTagRecord& b) noexcept {
    return label_table::label_less(a, b);
}

bool mission_tag_name_less(const MissionTagRecord& record, const char* name) noexcept {
    return label_table::label_name_less(record, name);
}

void mission_tags_sort(MissionTagRecord* first, MissionTagRecord* last) noexcept {
    label_table::labels_sort(first, last);
}

bool mission_tags_insert(
    MissionTagTable* table, const MissionTagRecord* block, uint32_t count
) noexcept {
    return label_table::labels_insert(
        table->records, &table->count, kMissionTagCapacity, block, count
    );
}

const MissionTagRecord* mission_tags_lower_bound(
    const MissionTagRecord* first, const MissionTagRecord* last, const char* name
) noexcept {
    return label_table::labels_lower_bound(first, last, name);
}

uint8_t mission_tags_find(const MissionTagTable* table, const char* name) noexcept {
    return label_table::labels_find(table->records, table->count, name);
}

const MissionTagRecord* mission_tags_entry(const MissionTagTable* table, uint8_t index) noexcept {
    return label_table::labels_entry(table->records, table->count, index);
}

bool register_ground_missions(MissionTagTable* table) noexcept {
    return mission_tags_insert(table, kGroundRecords, std::size(kGroundRecords));
}

bool register_air_missions(MissionTagTable* table) noexcept {
    return mission_tags_insert(table, kAirRecords, std::size(kAirRecords));
}

bool mission_tags_register_static(MissionTagTable* table) noexcept {
    bool ok = mission_tags_insert(table, kReadyRecords, std::size(kReadyRecords));
    ok = register_ground_missions(table) && ok;
    ok = register_air_missions(table) && ok;
    ok = mission_tags_insert(table, kCommandRecords, std::size(kCommandRecords)) && ok;
    return ok;
}

} // namespace oa::ui::console
