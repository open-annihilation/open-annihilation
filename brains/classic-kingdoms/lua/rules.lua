-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- The marks and numbers the computer player reads, by name.

local rules = {}

-- A unit's flags.
rules.unit_alive = 0x01000000
rules.unit_held = 0x1000
rules.unit_ready = 0x20
rules.unit_passed = 0x2000
rules.unit_marked = 0x100
rules.unit_class = 3
rules.class_ground = 1
rules.class_air = 2
rules.unit_structure = 0x02000000
rules.unit_armed = 0x08000000
rules.unit_airbase = 0x04000000
rules.fire_order = 0x000C0000
rules.fire_at_will = 0x80000
rules.weapon_select = 0xC0000000

-- A unit's activity.
rules.active = 1
rules.hidden = 4
rules.busy = 8
rules.paralysed = 0x10

-- An order's marks.
rules.order_busy = 8
rules.order_at_unit = 0x200
rules.order_at_point = 0x400
rules.order_droppable = 0x2000
rules.order_loose = 0x10000

-- A type's traits, capabilities and special marks.
rules.has_weapons = 0x00010000
rules.builder = 0x00000100
rules.airbase = 0x00000200
rules.can_fly = 0x00000800
rules.floater = 0x00080000
rules.feature = 0x01000000
rules.shoot_me = 0x00008000
rules.kamikaze = 0x10000000
rules.immune_paralyzer = 0x04000000
rules.targeting_upgrade = 0x00000400
rules.commander = 0x00040000
rules.gate = 0x40000000
rules.yard_solid = 0x80000000
rules.cant_capture = 0x00100000
rules.fire_at_random = 0x01000000
rules.cant_stone = 0x00000002
rules.cant_freeze = 0x00000004

-- A weapon's flags.
rules.damage_kind = 0x0F
rules.damage_paralyzer = 4
rules.to_air = 0x4000
rules.no_air = 0x8000
rules.dropped = 0x20
rules.command_fire = 0x20000

-- The squads of a seat, and what each band of them does.
rules.squad_count = 99
rules.builder_first = 1
rules.builder_last = 20
rules.spare_builder_first = 2
rules.ground_first = 21
rules.ground_last = 49
rules.naval_first = 51
rules.naval_last = 79
rules.air_first = 81
rules.air_last = 95
rules.idle_squad = 96
rules.reserve_squad = 97
rules.gathered_squad = 98

-- What the eight numbers of a builder squad hold.
rules.value_site = 0
rules.quota_builders = 1
rules.quota_ground = 2
rules.quota_air = 3
rules.quota_naval = 4
rules.budget_ground = 5
rules.budget_air = 6
rules.budget_naval = 7

-- What the eight numbers of a strike squad hold. The rest are its own.
rules.value_partner = 0
rules.value_spread = 1
rules.value_smallest = 2
rules.value_command = 3
rules.value_target = 4
rules.value_state = 5

-- The classes a squad counts its units by.
rules.class_any = 0
rules.class_building = 1
rules.class_builder = 2
rules.class_idle_builder = 3
rules.class_ground_army = 4
rules.class_air_army = 5
rules.class_naval_army = 6
rules.class_not_builder = 7

return rules
