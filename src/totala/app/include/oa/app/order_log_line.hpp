// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One order line of `--order-log`. The simulation hands over a plain notice;
// this is the only place that notice becomes JSON.
#pragma once

#include "oa/sim/match_runtime/order_hooks.hpp"

#include <string>
#include <string_view>

namespace oa::app {

/// Writes one order as a single JSON line, including the trailing newline.
///
/// Keys stay in this order: kind, tick, seat, unit, type, order, x, z,
/// target, build, queued. A missing target or build is null. queued is
/// true or false.
///
/// @param order the order a seat gave
/// @return the line
[[nodiscard]] inline std::string order_log_line(const oa::sim::match_runtime::IssuedOrder& order) {
    const auto append_json_string = [](std::string& out, std::string_view text) {
        static constexpr char hex[] = "0123456789abcdef";
        out.push_back('"');
        for (unsigned char byte : text) {
            if (byte == '\\' || byte == '"') {
                out.push_back('\\');
                out.push_back(static_cast<char>(byte));
            } else if (byte < 0x20) {
                out.append("\\u00");
                out.push_back(hex[byte >> 4]);
                out.push_back(hex[byte & 0x0f]);
            } else {
                out.push_back(static_cast<char>(byte));
            }
        }
        out.push_back('"');
    };
    std::string line = "{\"kind\":\"order\",\"tick\":";
    line.append(std::to_string(order.tick));
    line.append(",\"seat\":");
    line.append(std::to_string(order.seat));
    line.append(",\"unit\":");
    line.append(std::to_string(order.unit));
    line.append(",\"type\":");
    append_json_string(line, order.type);
    line.append(",\"order\":");
    append_json_string(line, order.order);
    line.append(",\"x\":");
    line.append(std::to_string(order.x));
    line.append(",\"z\":");
    line.append(std::to_string(order.z));
    line.append(",\"target\":");
    if (order.has_target)
        line.append(std::to_string(order.target));
    else
        line.append("null");
    line.append(",\"build\":");
    if (order.has_build)
        append_json_string(line, order.build);
    else
        line.append("null");
    line.append(",\"queued\":");
    line.append(order.queued ? "true" : "false");
    line.append("}\n");
    return line;
}

} // namespace oa::app
