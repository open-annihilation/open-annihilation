// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The buildings allies on other machines have queued (ui.allied-build-queues):
// the 65-byte message, a list sent whole and then as changes, a part lost on
// the way, and two machines telling each other their sites.

#include "oa/netgame/allied_queues.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

using namespace oa::netgame;

namespace {

using Record = std::array<uint8_t, private_record_bytes>;

void start_case(const char* name) {
    std::printf("allied queues: %s\n", name);
    std::fflush(stdout);
}

QueuedSite site(uint16_t across) {
    return {across, 200, 30, 7, 1};
}

/// A list of sites side by side, the first at a place across.
std::vector<QueuedSite> row(uint16_t from, std::size_t count) {
    std::vector<QueuedSite> out;
    for (std::size_t index = 0; index < count; ++index)
        out.push_back(site(static_cast<uint16_t>(from + index * 32)));
    return out;
}

void message_bytes() {
    start_case("message_bytes");
    QueueMessage message{};
    message.kind = QueueMessageKind::changes;
    message.number = 0x01020304;
    message.base = 0x01020303;
    message.parts = 1;
    message.count = 2;
    message.sites[0] = {{0x0111, 0x0222, 0x0033, 0x0044, 2}, false};
    message.sites[1] = {{0x0155, 0x0266, 0x0077, 0x0088, 1}, true};
    Record record{};
    encode_queue_message(message, record.data());
    Record wanted{5, 0, 0x60, 0x41, 2,    2, 4,    3, 2,    1, 3,    3, 2,
                  1, 0, 0,    1,    0,    2, 0x44, 0, 0x11, 1, 0x22, 2, 0x33,
                  0, 2, 0x88, 0,    0x55, 1, 0x66, 2, 0x77, 0, 0x81};
    OA_CHECK(record == wanted);
    QueueMessage read{};
    OA_CHECK(decode_queue_message(record.data(), record.size(), &read) == WireError::ok);
    OA_CHECK(read.number == message.number && read.base == message.base);
    OA_CHECK(read.count == 2 && read.sites == message.sites);

    // What no sender writes is refused.
    OA_CHECK(decode_queue_message(record.data(), 64, &read) == WireError::truncated);
    const auto refused = [&](std::size_t at, uint8_t value) {
        Record other = record;
        other[at] = value;
        return decode_queue_message(other.data(), other.size(), &read) == WireError::bad_argument;
    };
    OA_CHECK(refused(4, 1));     // another version
    OA_CHECK(refused(5, 4));     // no such kind
    OA_CHECK(refused(5, 1));     // a whole list with a base
    OA_CHECK(refused(14, 1));    // a part past the last
    OA_CHECK(refused(18, 6));    // more sites than fit
    OA_CHECK(refused(19, 0));    // a site of type 0 (its high byte is 0)
    OA_CHECK(refused(27, 0x12)); // no such facing
    OA_CHECK(refused(64, 1));    // the last byte
}

void lists() {
    start_case("lists");
    QueueSender sender;
    QueueReceiver receiver;
    const auto pass = [&](uint16_t part) { return receiver.take(sender.part(part)); };

    // The first list goes whole, in parts of five; it counts once all are there.
    const auto seven = row(100, 7);
    OA_CHECK(sender.start(seven, 1));
    OA_CHECK(sender.parts() == 2);
    OA_CHECK(!pass(1));
    OA_CHECK(receiver.sites().empty());
    OA_CHECK(pass(0));
    OA_CHECK(std::vector(receiver.sites().begin(), receiver.sites().end()) == seven);
    // A part that comes again is answered again.
    OA_CHECK(pass(0));
    sender.answered(receiver.answer());
    OA_CHECK(!sender.sending());
    OA_CHECK(!sender.start(seven, 2)); // nothing new

    // One site gone and one more go as two changes.
    auto next = row(132, 7);
    OA_CHECK(sender.start(next, 2));
    OA_CHECK(sender.part(0).kind == QueueMessageKind::changes && sender.part(0).count == 2);
    OA_CHECK(pass(0));
    OA_CHECK(std::vector(receiver.sites().begin(), receiver.sites().end()) == next);
    sender.answered(receiver.answer());

    // An ally that lost its list asks for a whole one.
    receiver = {};
    OA_CHECK(sender.start(seven, 3));
    OA_CHECK(pass(0));
    OA_CHECK(receiver.answer() == 0);
    sender.answered(0);
    OA_CHECK(sender.start(seven, 4));
    OA_CHECK(sender.part(0).kind == QueueMessageKind::whole);
    OA_CHECK(!pass(0));
    OA_CHECK(pass(1));
    OA_CHECK(receiver.answer() == 4 && receiver.sites().size() == 7);
    sender.answered(4);

    // No sites at all are one empty part.
    OA_CHECK(sender.start({}, 5));
    OA_CHECK(sender.parts() == 1 && sender.part(0).count == 0);
    OA_CHECK(pass(0));
    OA_CHECK(receiver.sites().empty());
}

/// Two machines, player 0 on one and player 1 on the other.
struct Pair {
    std::array<AlliedQueues, 2> machines;
    std::array<std::vector<QueuedSite>, 2> queued;
    std::array<bool, 2> wanted{};
    std::array<std::vector<Record>, 2> under_way; ///< by receiver
    uint32_t now{0xffffff00};                     // the clock wraps during the test
    bool allied{true};
    bool paused{};
    int drop{}; ///< records lost from now on
    int sent{};

    void run(uint32_t ms) {
        for (const uint32_t end = now + ms; now != end; now += 20) {
            for (std::size_t me = 0; me < 2; ++me) {
                AlliedQueues::Step step{};
                step.now_ms = now;
                step.wanted = wanted[me];
                step.paused = paused;
                step.allies[1 - me] = allied ? static_cast<uint32_t>(10 + me) : 0;
                machines[me].step(
                    step,
                    [&](std::vector<QueuedSite>& out) { out = queued[me]; },
                    [&](uint32_t, std::span<const uint8_t> bytes) {
                        ++sent;
                        if (drop > 0) {
                            --drop;
                            return true;
                        }
                        Record record{};
                        std::copy(bytes.begin(), bytes.end(), record.begin());
                        under_way[1 - me].push_back(record);
                        return true;
                    }
                );
            }
            for (std::size_t me = 0; me < 2; ++me)
                for (const auto& record : std::exchange(under_way[me], {}))
                    machines[me].receive(
                        static_cast<uint8_t>(1 - me), record.data(), record.size()
                    );
        }
    }

    std::vector<QueuedSite> seen(std::size_t me) const {
        const auto sites = machines[me].sites(static_cast<uint8_t>(1 - me));
        return {sites.begin(), sites.end()};
    }
};

void two_machines() {
    start_case("two_machines");
    Pair pair;
    pair.queued[1] = row(64, 12);
    pair.run(1000);
    OA_CHECK(pair.sent == 0); // nobody looks, so nothing goes out

    // Player 0 looks and sees player 1's sites, who does not look and is told nothing.
    pair.wanted[0] = true;
    pair.run(500);
    OA_CHECK(pair.seen(0) == pair.queued[1]);
    OA_CHECK(pair.seen(1).empty());

    // A change follows, its message lost once.
    pair.queued[1].pop_back();
    pair.run(20);
    pair.drop = 1;
    pair.run(1500);
    OA_CHECK(pair.seen(0) == pair.queued[1]);

    // The list stays while the ally still tells it, and goes once it has been silent for 10 s,
    // unless the game stands still.
    pair.run(15000);
    OA_CHECK(pair.seen(0) == pair.queued[1]);
    pair.paused = true;
    pair.drop = 100000;
    pair.run(12000);
    OA_CHECK(!pair.seen(0).empty());
    pair.paused = false;
    pair.run(40);
    OA_CHECK(pair.seen(0).empty());
    pair.drop = 0;
    pair.run(6000);
    OA_CHECK(pair.seen(0) == pair.queued[1]);

    // The end of the alliance takes the sites away at once.
    pair.allied = false;
    pair.run(20);
    OA_CHECK(pair.seen(0).empty());

    // With nobody looking the machines fall silent again.
    pair.allied = true;
    pair.run(500);
    pair.wanted[0] = false;
    pair.run(500);
    pair.sent = 0;
    pair.run(20000);
    OA_CHECK(pair.sent == 0);
}

} // namespace

int main() {
    message_bytes();
    lists();
    two_machines();
    return oa::test::check_exit_status();
}
