#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A stand-in for Kingdoms' online service that keeps houses by the service's own rules.

It answers what two copies of the game ask on their way into the Crusades' war
room, and everything about who is in a house: invitations, joining, declining,
leaving, a new champion and a new leader. It decides who may do what from its own
members and never from what a request claims. The rest of the service is left out.
"""

import re
import socketserver
import threading
from dataclasses import dataclass, field

YARD_PORT = 9120  # the only port the game looks for the yard master on
HOME = 1  # the area a player enters at login
HALL = 11  # the one gathering of every area
INVITED = 0x3000000
HONOUR, TERROR = 1, 2
LEADER, CHAMPION, ONLINE, WAITING = 0x01, 0x02, 0x08, 0x10
MOST_MEMBERS, MOST_INVITED = 128, 64
RESERVED = "{}[]<>:=%"


def record(command, **fields):
    """A record for the game: S_name is a text, I_name a decimal, U_name a hexadecimal number."""
    text = {"command": f"<S:command={command}>"}
    for key, value in fields.items():
        kind, name = key[0], key[2:]
        if kind == "S":
            value = "".join(f"%{RESERVED.index(c)}" if c in RESERVED else c for c in value)
        if value != "":
            text[name] = f"<{kind}:{name}={value:x}>" if kind == "U" else f"<{kind}:{name}={value}>"
    return "{[Rover" + "".join(text[name] for name in sorted(text)) + "]}"


def fields_of(text):
    """The fields of one request, by name."""
    found = {}
    for kind, name, value in re.findall(r"<(.):([^=]*)=([^>]*)>", text):
        if kind == "S":
            found[name] = re.sub(r"%(\d)", lambda at: RESERVED[int(at[1])], value)
        else:
            found[name] = int(value, 16 if kind == "U" else 10)
    return found


@dataclass
class Person:
    """Somebody with an account. Those of the war room who are no game have no connection."""

    user_id: int
    name: str
    side: int = 0
    rank: int = 2
    room: tuple | None = None
    connection: "Connection | None" = None


@dataclass
class House:
    """One house. Its members stand in the order they joined."""

    house_id: int
    name: str
    crest: int
    side: int
    members: list
    leader: int
    champion: int = 0
    invited: dict = field(default_factory=dict)  # the player's id, and who invited them


class Service:
    """The people and the houses, and who is connected."""

    def __init__(self, address, people, houses):
        self.address = address
        self.people = {person.user_id: person for person in people}
        self.houses = {house.house_id: house for house in houses}
        self.unreadable = False  # the houses cannot be read, so every change is refused
        self.changes = []  # each change asked for: who, its word, about whom, and the result
        self.lock = threading.RLock()
        self.servers = []
        for port, handler in ((YARD_PORT, Yard), (0, Connection)):
            server = socketserver.ThreadingTCPServer((address, port), handler, False)
            server.allow_reuse_address = server.daemon_threads = True
            server.service = self
            server.server_bind()
            server.server_activate()
            threading.Thread(target=server.serve_forever, daemon=True).start()
            self.servers.append(server)

    def stop(self):
        for server in self.servers:
            server.shutdown()
            server.server_close()

    def named(self, name):
        return next(person for person in self.people.values() if person.name == name)

    def house_of(self, user_id):
        return next((h for h in self.houses.values() if user_id in h.members), None)

    def invitation_of(self, user_id):
        """The house that invited a player first."""
        return next((h for h in self.houses.values() if user_id in h.invited), None)

    def team(self, user_id):
        if house := self.house_of(user_id):
            return house.house_id
        return INVITED if self.invitation_of(user_id) else 0

    def tell(self, user_id, *records):
        """Sends records to a player, when they are connected."""
        if connection := self.people[user_id].connection:
            connection.send(*records)

    def box(self, user_id, text):
        self.tell(user_id, record("system_alert", I_type=1, S_message=text))

    def change(self, sender, word, user_id, house_id):
        """Changes who is in a house when the rules allow it; tells whether it did."""
        house = self.houses.get(house_id)
        rule = {
            "Nominate": self.nominate, "Accept": self.accept, "Boot": self.boot,
            "Leave": self.leave, "SetChampion": self.set_champion, "SetLeader": self.set_leader,
        }.get(word)  # fmt: skip
        if self.unreadable or not house or not rule or user_id not in self.people:
            return False
        return rule(house, sender, self.people[user_id])

    def nominate(self, house, sender, person):
        user_id = person.user_id
        if (
            sender.user_id not in (house.leader, house.champion)
            or not person.room
            or self.house_of(user_id)
            or user_id in house.invited
            or person.side not in (0, house.side)
            or len(house.invited) >= MOST_INVITED
        ):
            return False
        house.invited[user_id] = sender.user_id
        self.tell(user_id, record(
            "system_alert", I_type=3, S_notification_type="HOUSE_INVITATION",
            S_message=f"{sender.name} has invited you to join the house {house.name}.",
            U_house_id=house.house_id, S_house_name=house.name, U_crest=house.crest,
        ))  # fmt: skip
        return True

    def accept(self, house, sender, person):
        if (
            person is not sender
            or sender.user_id not in house.invited
            or self.house_of(sender.user_id)
            or sender.side not in (0, house.side)
            or len(house.members) >= MOST_MEMBERS
        ):
            return False
        inviter = house.invited[sender.user_id]
        for other in self.houses.values():
            other.invited.pop(sender.user_id, None)
        house.members.append(sender.user_id)
        sender.side = house.side
        self.answered(inviter, sender, "accepted", house)
        return True

    def answered(self, inviter, person, how, house):
        self.box(
            inviter, f"{person.name} has {how} your invitation to join the house {house.name}."
        )

    def boot(self, house, sender, person):
        user_id = person.user_id
        if user_id in house.invited and sender.user_id in (user_id, house.leader):
            inviter = house.invited.pop(user_id)
            if person is sender:
                self.answered(inviter, sender, "declined", house)
            return True
        if (
            user_id not in house.members
            or user_id == house.leader
            or sender.user_id not in (user_id, house.leader)
        ):
            return False
        self.remove(house, user_id)
        return True

    def leave(self, house, sender, person):
        if person is not sender or sender.user_id not in house.members:
            return False
        led = sender.user_id == house.leader
        self.remove(house, sender.user_id)
        if not house.members:
            del self.houses[house.house_id]
        elif led:
            house.leader, house.champion = house.champion or house.members[0], 0
            self.box(
                house.leader,
                f"{sender.name} has left the house {house.name}. You are its leader now.",
            )
        return True

    @staticmethod
    def remove(house, user_id):
        house.members.remove(user_id)
        if house.champion == user_id:
            house.champion = 0

    @staticmethod
    def led_by(house, sender, person):
        """Tells whether the leader asks about another member."""
        return sender.user_id == house.leader != person.user_id and person.user_id in house.members

    def set_champion(self, house, sender, person):
        if not self.led_by(house, sender, person):
            return False
        house.champion = person.user_id
        return True

    def set_leader(self, house, sender, person):
        if not self.led_by(house, sender, person):
            return False
        house.leader = person.user_id
        if house.champion == person.user_id:
            house.champion = 0
        self.box(
            person.user_id, f"{sender.name} has made you the leader of the house {house.name}."
        )
        return True


class Link(socketserver.BaseRequestHandler):
    """A connection. Every byte is mixed with its place in the stream, which starts at 1."""

    def setup(self):
        self.service = self.server.service
        self.sent = self.received = 1
        self.sending = threading.Lock()

    @staticmethod
    def mixed(data, start):
        return bytes(byte ^ ((start + at) & 0xFF) for at, byte in enumerate(data))

    def send(self, *records):
        with self.sending:
            for text in records:
                data = text.encode("latin-1")
                self.request.sendall(self.mixed(data, self.sent))
                self.sent += len(data)

    def handle(self):
        waiting = b""
        while data := self.receive():
            waiting += self.mixed(data, self.received)
            self.received += len(data)
            while b"}" in waiting:
                one, waiting = waiting.split(b"}", 1)
                request = fields_of(one.decode("latin-1"))
                answer = getattr(self, "on_" + request.get("command", ""), None)
                if answer:
                    with self.service.lock:
                        answer(request)

    def receive(self):
        try:
            return self.request.recv(4096)
        except OSError:
            return b""


class Yard(Link):
    """The yard master, which names the servers."""

    def on_get_servers(self, _request):
        self.send(record("server_list", S_cluster_name="stand-in", S_domain="yard.test",
                         I_cluster_size=1, S_name="Stand-in", I_last=1))  # fmt: skip

    def on_connect(self, _request):
        address, port = self.service.servers[1].server_address
        self.send(record("connect_to", S_ip=address, I_port=port, I_result=0))


class Connection(Link):
    """One game's session."""

    person = None

    def finish(self):
        with self.service.lock:
            if self.person and self.person.connection is self:
                self.leave_room()
                self.person.connection = None

    def on_connect_type(self, _request):
        self.send(record("connect_info", S_seed="stand-in", S_type="server", S_compression="text"))

    def on_login(self, request):
        self.person = self.service.named(request["username"])
        self.person.connection = self
        self.send(record("login_confirmed", U_user_id=self.person.user_id, U_area_id=HOME,
                         I_result=0))  # fmt: skip

    def on_logout(self, _request):
        self.send(record("logout_confirmed"))

    def on_get_profile(self, request):
        person = self.service.people[request.get("user_id") or self.person.user_id]
        user_id = person.user_id
        house = self.service.invitation_of(user_id)
        if person is self.person and house and not self.service.house_of(user_id):
            self.send(record(
                "profile_info", U_user_id=user_id, U_HOUSE_INVITE_ID=house.house_id,
                S_HOUSE_INVITE_NAME=house.name, U_HOUSE_INVITE_CREST=house.crest, I_last=0,
            ))  # fmt: skip
        side = {"I_CRUSADES_ALLEGIANCE": person.side} if person.side else {}
        # The user status is a beta tester's, which opens the houses.
        self.send(record(
            "profile_info", U_user_id=user_id, S_LOGINNAME=person.name, I_ICON=1,
            S_ALLEGIANCE="A", I_USER_STATUS=5, U_TEAM_ID=self.service.team(user_id),
            I_CRUSADES_RANK=person.rank, I_last=1, **side,
        ))  # fmt: skip

    # ---- Gatherings ----

    def on_get_areas(self, _request):
        self.send(record("chat_area", U_area_id=HOME, S_name="Halls of Darien", I_activity=3,
                         I_last=1))  # fmt: skip

    def on_get_rooms(self, request):
        self.send(record(
            "room_list", U_area_id=request["area_id"], U_room_id=HALL, S_name="Great Hall",
            I_users=2, I_type=1, I_needs_pw=0, I_full=0, I_last=1, S_change="add",
        ))  # fmt: skip

    def seat(self, person, change="add"):
        """The row of a person in the roster of the gathering they are in."""
        area, room = person.room
        return record(
            "room_info", U_area_id=area, U_room_id=room, U_user_id=person.user_id,
            S_username=person.name, I_latency=1, I_icon=1, I_rank=person.rank,
            S_allegiance=str(person.side or HONOUR), S_change=change,
            U_TEAM_ID=self.service.team(person.user_id),
        )  # fmt: skip

    def beside(self):
        """The others in the player's gathering."""
        return [
            person for person in self.service.people.values()
            if person is not self.person and person.room and person.room == self.person.room
        ]  # fmt: skip

    def leave_room(self):
        if self.person.room:
            for other in self.beside():
                self.service.tell(other.user_id, self.seat(self.person, "delete"))
            self.person.room = None

    def on_enter_room(self, request):
        room = request["area_id"], request["room_id"]
        self.leave_room()
        self.person.room = room
        self.send(record("entered_room", U_area_id=room[0], U_room_id=room[1], I_result=0),
                  self.seat(self.person))  # fmt: skip
        for other in self.beside():
            self.send(self.seat(other))
            self.service.tell(other.user_id, self.seat(self.person))

    def on_leave_room(self, request):
        self.leave_room()
        self.send(record("left_room", U_area_id=request["area_id"], U_room_id=request["room_id"],
                         I_result=0))  # fmt: skip

    def on_enter_battles(self, request):
        self.send(record("battles_entered", U_area_id=request["area_id"], I_result=0))

    def on_leave_battles(self, request):
        self.send(record("battles_left", U_area_id=request["area_id"], I_result=0))

    def on_enter_metagame(self, _request):
        self.send(record("metagame_enter_conf", I_result=0, S_darien_id="second"),
                  record("metagame_overview"))  # fmt: skip

    def on_leave_metagame(self, _request):
        self.send(record("metagame_leave_conf", I_result=0))

    # ---- Houses ----

    def on_house_info_req(self, request):
        house_id, kind = request["house_id"], request["type"]
        house = self.service.houses.get(house_id)
        if kind == "members":
            self.send(*self.members(house_id, house))
        elif house and kind == "core_info":
            self.send(record("house_core", U_house_id=house_id, S_name=house.name,
                             U_fealty_uid=house.leader))  # fmt: skip
        elif house and kind == "overview":
            self.send(record("house_overview", U_house_id=house_id, S_orders="Hold the pass"))
        elif house and kind == "history":
            self.send(record("house_history", U_house_id=house_id,
                             S_description="Founded on 26 December 2026"))  # fmt: skip

    def members(self, house_id, house):
        """The member list, sixteen to a record; empty for no house."""
        rows = [*house.members, *house.invited] if house else []
        for start in range(0, max(len(rows), 1), 16):
            part = [self.service.people[user_id] for user_id in rows[start:start + 16]]
            yield record(
                "house_members", U_house_id=house_id,
                S_user_ids=" ".join(f"{person.user_id:x}" for person in part),
                S_user_names=" ".join(person.name for person in part),
                S_status=" ".join(self.status(house, person) for person in part),
                I_last=int(start + 16 >= len(rows)),
            )  # fmt: skip

    @staticmethod
    def status(house, person):
        bits = 0x40 | (ONLINE if person.room else 0)
        if person.user_id in house.invited:
            bits |= WAITING
        if person.user_id == house.leader:
            bits |= LEADER
        elif person.user_id == house.champion:
            bits |= CHAMPION
        return chr(bits)

    def on_set_house_member_info(self, request):
        word, user_id, house_id = request["type"], request["uid"], request["houseid"]
        house = self.service.houses.get(house_id)
        # The answer calls the boot of somebody who is not a member yet a rejection.
        answered = "Reject" if word == "Boot" and house and user_id in house.invited else word
        done = self.service.change(self.person, word, user_id, house_id)
        self.service.changes.append((self.person.name, word, user_id, done))
        self.send(record("house_member_info_set_conf", U_result=int(done), S_type=answered))
