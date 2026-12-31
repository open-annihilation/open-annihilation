// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/allied_queues.hpp"

#include "oa/base/bytes.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace oa::netgame {

namespace {

constexpr std::size_t sub_id_offset = 2;
constexpr std::size_t length_offset = 3;
constexpr std::size_t version_offset = 4;
constexpr std::size_t kind_offset = 5;
constexpr std::size_t number_offset = 6;
constexpr std::size_t base_offset = 10;
constexpr std::size_t part_offset = 14;
constexpr std::size_t parts_offset = 16;
constexpr std::size_t count_offset = 18;
constexpr std::size_t sites_offset = 19;
constexpr std::size_t site_bytes = 9;
constexpr std::size_t last_offset = private_record_bytes - 1;
constexpr uint8_t facing_mask = 3;
constexpr uint8_t taken_off_bit = 0x80;

/// How often the player's own orders are read while an ally wants them.
constexpr uint32_t look_ms = 100;
/// How often a status goes to an ally that sends queue messages, and to one that has not yet.
constexpr uint32_t status_ms = 2000;
constexpr uint32_t first_status_ms = 5000;
/// How long an ally's wish lasts, and its list once it falls silent.
constexpr uint32_t wish_ms = 6000;
constexpr uint32_t silent_ms = 10000;
/// How long the last part waits for its answer before the parts go again.
constexpr uint32_t answer_ms = 1000;
/// Messages a second to all allies together, and at once.
constexpr uint32_t messages_per_second = 200;
constexpr uint32_t messages_at_once = 20;

/// Tells whether a list's number comes after another's, on the wrapping count.
bool later(uint32_t number, uint32_t than) noexcept {
    return number != than && static_cast<int32_t>(number - than) > 0;
}

} // namespace

bool is_queue_message(const uint8_t* record, std::size_t size) noexcept {
    return is_private_chat(record, size) && size > version_offset &&
           record[sub_id_offset] == private_sub_allied_queue &&
           record[length_offset] == private_record_bytes &&
           record[version_offset] == queue_message_version;
}

WireError
decode_queue_message(const uint8_t* record, std::size_t size, QueueMessage* out) noexcept {
    if (out == nullptr || !is_queue_message(record, size))
        return WireError::bad_argument;
    if (size < private_record_bytes)
        return WireError::truncated;
    QueueMessage message{};
    const uint8_t kind = record[kind_offset];
    if (kind < static_cast<uint8_t>(QueueMessageKind::whole) ||
        kind > static_cast<uint8_t>(QueueMessageKind::status) || record[last_offset] != 0)
        return WireError::bad_argument;
    message.kind = static_cast<QueueMessageKind>(kind);
    message.number = load_u32(record + number_offset);
    message.base = load_u32(record + base_offset);
    message.part = load_u16(record + part_offset);
    message.parts = load_u16(record + parts_offset);
    message.count = record[count_offset];
    if (message.kind == QueueMessageKind::status) {
        if (message.base > (queue_status_wants | queue_status_answers) || message.part != 0 ||
            message.parts != 0 || message.count != 0)
            return WireError::bad_argument;
        *out = message;
        return WireError::ok;
    }
    const bool last = message.part + 1 == message.parts;
    if (message.number == 0 || message.parts == 0 || message.parts > queue_parts_max ||
        message.part >= message.parts || message.count > queue_sites_per_message ||
        (!last && message.count != queue_sites_per_message) ||
        (message.count == 0 && message.parts != 1) ||
        (message.kind == QueueMessageKind::whole && message.base != 0))
        return WireError::bad_argument;
    for (std::size_t index = 0; index < message.count; ++index) {
        const uint8_t* at = record + sites_offset + index * site_bytes;
        const uint8_t turn = at[8];
        auto& change = message.sites[index];
        change.site = {
            load_u16(at + 2),
            load_u16(at + 4),
            load_u16(at + 6),
            load_u16(at),
            static_cast<uint8_t>(turn & facing_mask)
        };
        change.taken_off = (turn & taken_off_bit) != 0;
        if (change.site.type_index == 0 || (turn & ~(facing_mask | taken_off_bit)) != 0 ||
            (change.taken_off && message.kind == QueueMessageKind::whole))
            return WireError::bad_argument;
    }
    *out = message;
    return WireError::ok;
}

void encode_queue_message(const QueueMessage& message, uint8_t* out) noexcept {
    std::memset(out, 0, private_record_bytes);
    out[0] = static_cast<uint8_t>(RecordType::chat);
    out[sub_id_offset] = private_sub_allied_queue;
    out[length_offset] = static_cast<uint8_t>(private_record_bytes);
    out[version_offset] = queue_message_version;
    out[kind_offset] = static_cast<uint8_t>(message.kind);
    store_u32(out + number_offset, message.number);
    store_u32(out + base_offset, message.base);
    store_u16(out + part_offset, message.part);
    store_u16(out + parts_offset, message.parts);
    const auto count = std::min<std::size_t>(message.count, queue_sites_per_message);
    out[count_offset] = static_cast<uint8_t>(count);
    for (std::size_t index = 0; index < count; ++index) {
        uint8_t* at = out + sites_offset + index * site_bytes;
        const auto& change = message.sites[index];
        store_u16(at, change.site.type_index);
        store_u16(at + 2, change.site.across);
        store_u16(at + 4, change.site.down);
        store_u16(at + 6, change.site.height);
        at[8] = static_cast<uint8_t>(
            (change.site.facing & facing_mask) | (change.taken_off ? taken_off_bit : 0)
        );
    }
}

void order_queued_sites(std::vector<QueuedSite>& sites) {
    std::sort(sites.begin(), sites.end());
    sites.erase(std::unique(sites.begin(), sites.end()), sites.end());
    if (sites.size() > queue_sites_max)
        sites.resize(queue_sites_max);
}

void QueueSender::answered(uint32_t number) {
    if (sending_ && number == number_) {
        held_.swap(newer_);
        held_number_ = number_;
        sending_ = false;
    } else if (number == 0 && (!sending_ || kind_ == QueueMessageKind::changes)) {
        // The ally holds no list the changes could start from.
        held_number_ = 0;
        sending_ = false;
    }
}

bool QueueSender::start(std::span<const QueuedSite> sites, uint32_t number) {
    if (sending_ ||
        (held_number_ != 0 && std::equal(sites.begin(), sites.end(), held_.begin(), held_.end())))
        return false;
    newer_.assign(sites.begin(), sites.end());
    changes_.clear();
    base_ = held_number_;
    kind_ = QueueMessageKind::changes;
    if (base_ != 0) {
        std::vector<QueuedSite> some;
        std::set_difference(
            held_.begin(), held_.end(), newer_.begin(), newer_.end(), std::back_inserter(some)
        );
        for (const auto& site : some)
            changes_.push_back({site, true});
        some.clear();
        std::set_difference(
            newer_.begin(), newer_.end(), held_.begin(), held_.end(), std::back_inserter(some)
        );
        for (const auto& site : some)
            changes_.push_back({site, false});
    }
    if (base_ == 0 || changes_.size() >= newer_.size()) {
        kind_ = QueueMessageKind::whole;
        base_ = 0;
        changes_.clear();
        for (const auto& site : newer_)
            changes_.push_back({site, false});
    }
    number_ = number;
    sending_ = true;
    return true;
}

uint16_t QueueSender::parts() const noexcept {
    const auto parts = (changes_.size() + queue_sites_per_message - 1) / queue_sites_per_message;
    return static_cast<uint16_t>(std::max<std::size_t>(parts, 1));
}

QueueMessage QueueSender::part(uint16_t index) const {
    QueueMessage message{};
    message.kind = kind_;
    message.number = number_;
    message.base = base_;
    message.part = index;
    message.parts = parts();
    for (std::size_t at = index * queue_sites_per_message;
         at < changes_.size() && message.count < queue_sites_per_message;
         ++at)
        message.sites[message.count++] = changes_[at];
    return message;
}

bool QueueReceiver::take(const QueueMessage& message) {
    if (message.kind == QueueMessageKind::status)
        return false;
    if (number_ != 0 && !later(message.number, number_))
        return message.number == number_;
    if (message.kind == QueueMessageKind::changes &&
        (lost_ || number_ == 0 || message.base != number_)) {
        lost_ = true;
        return true;
    }
    if (pending_number_ != message.number) {
        if (pending_number_ != 0 && !later(message.number, pending_number_))
            return false;
        pending_number_ = message.number;
        pending_base_ = message.base;
        pending_kind_ = message.kind;
        pending_.assign(message.parts * queue_sites_per_message, {});
        pending_size_ = 0;
        have_.assign(message.parts, 0);
    }
    if (have_.size() != message.parts || pending_kind_ != message.kind ||
        pending_base_ != message.base)
        return false;
    std::copy_n(
        message.sites.begin(),
        message.count,
        pending_.begin() + static_cast<std::ptrdiff_t>(message.part * queue_sites_per_message)
    );
    have_[message.part] = 1;
    if (message.part + 1 == message.parts)
        pending_size_ = message.part * queue_sites_per_message + message.count;
    if (std::find(have_.begin(), have_.end(), 0) != have_.end())
        return false;
    pending_.resize(pending_size_);
    if (message.kind == QueueMessageKind::whole)
        sites_.clear();
    for (const auto& change : pending_)
        if (change.taken_off)
            std::erase(sites_, change.site);
        else
            sites_.push_back(change.site);
    order_queued_sites(sites_);
    number_ = message.number;
    lost_ = false;
    pending_number_ = 0;
    pending_.clear();
    have_.clear();
    return true;
}

void AlliedQueues::step(const Step& step, const Collect& collect, const Send& send) {
    const uint32_t passed = started_ ? step.now_ms - now_ms_ : 0;
    started_ = true;
    now_ms_ = step.now_ms;
    credit_ = std::min(
        messages_at_once * 1000, credit_ + std::min<uint32_t>(passed, 1000) * messages_per_second
    );
    if (step.wanted != wanted_) {
        wanted_ = step.wanted;
        for (auto& ally : allies_)
            ally.answer_due = true;
    }
    bool wants = false;
    for (std::size_t slot = 0; slot < allies_.size(); ++slot) {
        auto& ally = allies_[slot];
        if (ally.id != step.allies[slot]) {
            ally = {};
            ally.id = step.allies[slot];
        }
        if (ally.id == 0)
            continue;
        if (ally.wants && now_ms_ - ally.asked_ms >= wish_ms) {
            ally.wants = false;
            ally.sender.stop();
        }
        if (!step.paused && !ally.receiver.empty() && now_ms_ - ally.heard_ms >= silent_ms)
            ally.receiver = {};
        wants = wants || ally.wants;
    }
    if (wants && (!looked_ || now_ms_ - looked_ms_ >= look_ms)) {
        looked_ = true;
        looked_ms_ = now_ms_;
        own_.clear();
        collect(own_);
        order_queued_sites(own_);
        for (auto& ally : allies_) {
            if (!ally.wants || ally.sender.sending())
                continue;
            const uint32_t number = number_ + 1 != 0 ? number_ + 1 : 1;
            if (ally.sender.start(own_, number)) {
                number_ = number;
                ally.next_part = 0;
            }
        }
    }
    // One message for each ally in turn, until none has one due.
    for (std::size_t idle = 0; credit_ >= 1000 && idle < allies_.size();) {
        auto& ally = allies_[next_ally_];
        next_ally_ = static_cast<uint8_t>((next_ally_ + 1) % allies_.size());
        bool sent = false;
        if (ally.id != 0 && !send_next(ally, send, sent))
            return;
        if (!sent) {
            ++idle;
            continue;
        }
        idle = 0;
        credit_ -= 1000;
    }
}

bool AlliedQueues::send_next(Ally& ally, const Send& send, bool& sent) {
    std::array<uint8_t, private_record_bytes> record{};
    const bool status_due =
        !ally.status_sent || now_ms_ - ally.status_ms >= (ally.known ? status_ms : first_status_ms);
    if (ally.answer_due || ((wanted_ || ally.wants) && status_due)) {
        QueueMessage status{};
        status.number = ally.receiver.answer();
        status.base = (wanted_ ? queue_status_wants : 0) | (ally.wants ? queue_status_answers : 0);
        encode_queue_message(status, record.data());
        if (!send(ally.id, record))
            return false;
        ally.answer_due = false;
        ally.status_sent = true;
        ally.status_ms = now_ms_;
        sent = true;
        return true;
    }
    if (!ally.wants || !ally.sender.sending())
        return true;
    if (ally.next_part == ally.sender.parts()) {
        if (now_ms_ - ally.round_ms < answer_ms)
            return true;
        ally.next_part = 0;
    }
    encode_queue_message(ally.sender.part(ally.next_part), record.data());
    if (!send(ally.id, record))
        return false;
    if (++ally.next_part == ally.sender.parts())
        ally.round_ms = now_ms_;
    sent = true;
    return true;
}

void AlliedQueues::receive(uint8_t slot, const uint8_t* record, std::size_t size) {
    QueueMessage message{};
    if (slot >= allies_.size() || allies_[slot].id == 0 ||
        decode_queue_message(record, size, &message) != WireError::ok)
        return;
    auto& ally = allies_[slot];
    if (message.kind != QueueMessageKind::status) {
        if (!wanted_)
            return;
        ally.known = true;
        ally.heard_ms = now_ms_;
        ally.answer_due = ally.receiver.take(message) || ally.answer_due;
        return;
    }
    ally.known = true;
    if ((message.base & queue_status_answers) != 0)
        ally.heard_ms = now_ms_;
    const bool wants = (message.base & queue_status_wants) != 0;
    if (wants) {
        ally.asked_ms = now_ms_;
        if (!ally.wants) {
            looked_ = false;
            ally.status_sent = false;
        }
    } else {
        ally.sender.stop();
    }
    ally.wants = wants;
    ally.sender.answered(message.number);
}

std::span<const QueuedSite> AlliedQueues::sites(uint8_t slot) const noexcept {
    return slot < allies_.size() ? allies_[slot].receiver.sites() : std::span<const QueuedSite>{};
}

void AlliedQueues::clear() {
    for (auto& ally : allies_)
        ally = {};
    own_.clear();
    wanted_ = false;
    looked_ = false;
    started_ = false;
    credit_ = 0;
}

} // namespace oa::netgame
