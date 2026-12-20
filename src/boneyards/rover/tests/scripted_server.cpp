// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Scripted in-memory server behind Rover's fake socket table.

#include "scripted_server.hpp"

#include "oa/rover/cipher.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace oa::rover::test {

constexpr RoverSocket kFirstSocket = 0x7000;
constexpr int kStreamCount = 4;
constexpr int kBufferSize = 4096;

// One connection: what the server has sent and the client not yet read,
// enciphered, and the client's text not yet answered, deciphered.
struct ScriptedStream {
    bool open{};
    ScriptedRole role{ScriptedRole::None};
    bool ended{}; // the server closed its side
    uint32_t to_client{OA_ROVER_CIPHER_FIRST_COUNTER};
    uint32_t from_client{OA_ROVER_CIPHER_FIRST_COUNTER};
    char unread[kBufferSize]{};
    int unread_length{};
    char text[kBufferSize]{};
    int text_length{};
};

namespace {

// The select thread waits on this lock. On Windows that thread is a system
// thread, so the wait is a kernel condition variable rather than the C++ one.
struct Network {
#if defined(_WIN32)
    CRITICAL_SECTION mutex;
    CONDITION_VARIABLE changed;

    Network() {
        InitializeCriticalSection(&mutex);
        InitializeConditionVariable(&changed);
    }

    ~Network() { DeleteCriticalSection(&mutex); }
#else
    std::mutex mutex;
    std::condition_variable changed;
#endif

    void enter() {
#if defined(_WIN32)
        EnterCriticalSection(&mutex);
#else
        mutex.lock();
#endif
    }

    void leave() {
#if defined(_WIN32)
        LeaveCriticalSection(&mutex);
#else
        mutex.unlock();
#endif
    }

    void notify() {
#if defined(_WIN32)
        WakeAllConditionVariable(&changed);
#else
        changed.notify_all();
#endif
    }

    // The lock is held by the caller. It is released while waiting and held again after.
    bool wait_ms(uint32_t timeout_ms) {
#if defined(_WIN32)
        return SleepConditionVariableCS(&changed, &mutex, timeout_ms) != FALSE;
#else
        std::unique_lock<std::mutex> hold(mutex, std::adopt_lock);
        const bool signaled = changed.wait_for(hold, std::chrono::milliseconds(timeout_ms)) !=
                              std::cv_status::timeout;
        hold.release();
        return signaled;
#endif
    }

    ScriptedStream streams[kStreamCount]{};
};

struct NetHold {
    Network& net;

    explicit NetHold(Network& network) : net(network) { net.enter(); }

    ~NetHold() { net.leave(); }

    NetHold(const NetHold&) = delete;
    NetHold& operator=(const NetHold&) = delete;
};

Network g_net;
const RoverPlatform* g_native = nullptr;
ScriptedServerConfig g_config{};
std::atomic<bool> g_yard_master_closed{false};
std::atomic<uint16_t> g_dialled_yard_port{0};

ScriptedStream* stream_for(RoverSocket socket) {
    int32_t index = static_cast<int32_t>(socket - kFirstSocket);
    if (index < 0 || index >= kStreamCount || !g_net.streams[index].open)
        return nullptr;
    return &g_net.streams[index];
}

// Enciphers or deciphers a stream's bytes in place, as the link does.
void transform(uint32_t& counter, char* bytes, int length) {
    rover_cipher_apply(&counter, reinterpret_cast<uint8_t*>(bytes), length);
}

RoverSocket fake_create() {
    NetHold hold(g_net);
    for (int i = 0; i < kStreamCount; ++i) {
        if (!g_net.streams[i].open) {
            g_net.streams[i] = ScriptedStream{};
            g_net.streams[i].open = true;
            return kFirstSocket + i;
        }
    }
    return OA_ROVER_SOCKET_INVALID;
}

bool fake_connect_start(RoverSocket socket, uint32_t, uint16_t port) {
    NetHold hold(g_net);
    ScriptedStream* stream = stream_for(socket);
    if (!stream)
        return false;
    if (port != g_config.boneyard_port)
        g_dialled_yard_port = port;
    stream->role = port == g_config.yard_port       ? ScriptedRole::YardMaster
                   : port == g_config.boneyard_port ? ScriptedRole::Boneyard
                                                    : ScriptedRole::None;
    g_net.notify();
    return stream->role != ScriptedRole::None;
}

// Winsock's select over the streams: a connected stream is always writable,
// readable while the server has unread bytes or has closed, never failed.
int32_t fake_select(
    const RoverSocket* sockets,
    const uint8_t* interest,
    uint8_t* ready,
    int32_t count,
    uint32_t timeout_ms
) {
    NetHold hold(g_net);
    const uint32_t start = g_native->clock_ms();
    for (;;) {
        int32_t found = 0;
        for (int32_t i = 0; i < count; ++i) {
            ready[i] = 0;
            const ScriptedStream* stream = stream_for(sockets[i]);
            if (!stream || stream->role == ScriptedRole::None)
                continue;
            if (interest[i] & OA_ROVER_SOCKET_WRITABLE)
                ready[i] |= OA_ROVER_SOCKET_WRITABLE;
            if ((interest[i] & OA_ROVER_SOCKET_READABLE) &&
                (stream->unread_length > 0 || stream->ended))
                ready[i] |= OA_ROVER_SOCKET_READABLE;
            if (ready[i])
                ++found;
        }
        if (found)
            return found;
        const uint32_t elapsed = g_native->clock_ms() - start;
        if (elapsed >= timeout_ms)
            return 0;
        if (!g_net.wait_ms(timeout_ms - elapsed))
            return 0;
    }
}

int32_t fake_recv(RoverSocket socket, void* buffer, int32_t capacity) {
    NetHold hold(g_net);
    ScriptedStream* stream = stream_for(socket);
    if (!stream)
        return -1;
    if (stream->unread_length == 0)
        return stream->ended ? 0 : OA_ROVER_IO_WOULD_BLOCK;
    int32_t length = stream->unread_length < capacity ? stream->unread_length : capacity;
    memcpy(buffer, stream->unread, static_cast<size_t>(length));
    memmove(
        stream->unread, stream->unread + length, static_cast<size_t>(stream->unread_length - length)
    );
    stream->unread_length -= length;
    return length;
}

int32_t fake_send(RoverSocket socket, const void* data, int32_t length) {
    NetHold hold(g_net);
    ScriptedStream* stream = stream_for(socket);
    if (!stream || stream->text_length + length >= kBufferSize)
        return -1;
    char* at = stream->text + stream->text_length;
    memcpy(at, data, static_cast<size_t>(length));
    transform(stream->from_client, at, length);
    stream->text_length += length;
    while (char* end = static_cast<char*>(memchr(stream->text, '}', stream->text_length))) {
        int record_length = static_cast<int>(end - stream->text) + 1;
        char record[kBufferSize];
        memcpy(record, stream->text, static_cast<size_t>(record_length));
        record[record_length] = '\0';
        memmove(
            stream->text,
            stream->text + record_length,
            static_cast<size_t>(stream->text_length - record_length)
        );
        stream->text_length -= record_length;
        if (g_config.answer)
            g_config.answer(stream->role, *stream, record, g_config.context);
    }
    return length;
}

// The server answers the client's half close by closing too.
void fake_shutdown_send(RoverSocket socket) {
    NetHold hold(g_net);
    if (ScriptedStream* stream = stream_for(socket)) {
        stream->ended = true;
        g_net.notify();
    }
}

void fake_close(RoverSocket socket) {
    NetHold hold(g_net);
    if (ScriptedStream* stream = stream_for(socket)) {
        if (stream->role == ScriptedRole::YardMaster)
            g_yard_master_closed = true;
        stream->open = false;
        g_net.notify();
    }
}

int32_t fake_pending_error(RoverSocket) {
    return 0;
}

} // namespace

void scripted_server_install(
    RoverPlatform& platform, const RoverPlatform* native, const ScriptedServerConfig& config
) {
    {
        NetHold hold(g_net);
        for (ScriptedStream& stream : g_net.streams)
            stream = ScriptedStream{};
        g_native = native;
        g_config = config;
    }
    scripted_server_reset_stats();
    platform = *native;
    platform.tcp_create = fake_create;
    platform.tcp_connect_start = fake_connect_start;
    platform.tcp_select = fake_select;
    platform.tcp_recv = fake_recv;
    platform.tcp_send = fake_send;
    platform.tcp_shutdown_send = fake_shutdown_send;
    platform.tcp_close = fake_close;
    platform.tcp_pending_error = fake_pending_error;
}

void scripted_server_reset_stats() {
    g_yard_master_closed = false;
    g_dialled_yard_port = 0;
}

void scripted_server_reply(ScriptedStream& stream, const char* record) {
    int length = static_cast<int>(strlen(record));
    if (stream.unread_length + length > kBufferSize)
        return;
    char* at = stream.unread + stream.unread_length;
    memcpy(at, record, static_cast<size_t>(length));
    transform(stream.to_client, at, length);
    stream.unread_length += length;
    g_net.notify();
}

bool scripted_server_yard_master_closed() {
    return g_yard_master_closed.load();
}

uint16_t scripted_server_dialled_yard_port() {
    return g_dialled_yard_port.load();
}

} // namespace oa::rover::test
