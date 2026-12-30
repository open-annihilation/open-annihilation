// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where the endpoint's events go (endpoint_events.hpp).
#include "endpoint_events.hpp"

#include <string_view>

namespace oa::app::automation {

EventHooks endpoint_hooks(Endpoint& endpoint) {
    EventHooks hooks;
    hooks.context = &endpoint;
    hooks.wanted = [](void* context, uint32_t kind) {
        return static_cast<Endpoint*>(context)->subscribed(kind);
    };
    hooks.begin = [](void* context, std::string_view kind) {
        return static_cast<Endpoint*>(context)->begin_event(kind);
    };
    hooks.send = [](void* context, JsonWriter& event) {
        static_cast<Endpoint*>(context)->send_event(event);
    };
    return hooks;
}

void answer_subscribe(Endpoint& endpoint, const Request& request, Answer& answer) {
    const Json* events = request.fields.find("events");
    uint32_t kinds = 0;
    bool understood = events != nullptr;
    if (understood && events->type() == JsonType::string) {
        understood = *events->string() == "all";
        kinds = event_kind::all;
    } else if (understood && events->type() == JsonType::array) {
        for (const Json& name : events->elements()) {
            const uint32_t kind = name.string() != nullptr ? event_kind_named(*name.string()) : 0;
            understood = understood && kind != 0;
            kinds |= kind;
        }
    } else {
        understood = false;
    }
    if (!understood) {
        answer.refuse(
            "bad_request",
            "events is \"all\" or a list of the kinds of event the endpoint sends",
            "events"
        );
        return;
    }
    if ((kinds & event_kind::screen) != 0 && (endpoint.subscriptions() & event_kind::screen) == 0)
        announce_screen(*endpoint.game().screen_watch(endpoint.game().context));
    endpoint.subscribe(kinds);
    JsonWriter& json = answer.json;
    json.key("events");
    json.begin_array();
    for (const EventKindName& kind : event_kind_names())
        if ((kinds & kind.kind) != 0)
            json.string(kind.name);
    json.end_array();
}

void send_frame_events(Endpoint& endpoint, FrameStage stage) {
    if (stage != FrameStage::pump)
        return;
    const ServedGameHooks& game = endpoint.game();
    game.send_events(game.context, endpoint);
}

} // namespace oa::app::automation
