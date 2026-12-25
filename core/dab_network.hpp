// =============================================================================
// SYNWAVE - core/dab_network.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The network settings of a DAB multiplex: ZeroMQ encoder inputs, live changes and further EDI destinations, as
// SYNWAVE-SERVER reports and takes them (the multiplex of the streaming stations, POST /api/stations/network, and the
// DAB chain, multiplex.apply with `network`), and the external encoder of a station. The server and the services check
// every value again; what is checked here only spares a person an order that would be refused. No radio output.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "detail.hpp"
#include "json.hpp"
#include "screen_text.hpp"

namespace synwave::hmi {

constexpr std::size_t kMaxDestinations = 16;
constexpr std::size_t kMaxZmqInputs = 32;   // the screen keeps no more
constexpr int kMaxFec = 5;

struct NetDestination {
    int id = 0;
    bool tcp = false;  // else UDP
    std::string address = "127.0.0.1";
    int port = 0;
    bool pft = false;  // UDP only
    int fec = -1;      // UDP with PFT only; below 0: none
    bool enabled = false;
};

struct NetInput {  // a ZeroMQ encoder of the DAB chain, one for a sub-channel
    int subchannel = 0;
    std::string address = "127.0.0.1";
    int port = 0;
};

struct NetSettings {
    bool zmq_enabled = false;
    bool watch_multiplex = false;
    std::vector<NetInput> inputs;  // of the DAB chain; the stations set theirs each one
    std::vector<NetDestination> destinations;
};

// Dotted IPv4, as the server asks: four numbers from 0 to 255 without leading zeros.
inline bool net_ipv4(std::string_view text) {
    int parts = 0;
    std::size_t at = 0;
    while (parts < 4) {
        std::size_t digits = 0;
        int value = 0;
        while (at < text.size() && text[at] >= '0' && text[at] <= '9' && digits < 4) {
            value = value * 10 + (text[at] - '0');
            ++at;
            ++digits;
        }
        if (digits == 0 || digits > 3 || value > 255 || (digits > 1 && text[at - digits] == '0')) {
            return false;
        }
        ++parts;
        if (parts < 4) {
            if (at >= text.size() || text[at] != '.') {
                return false;
            }
            ++at;
        }
    }
    return at == text.size();
}

inline bool net_port(int port) { return port >= 1 && port <= 65535; }

// The first number from 1 to 16 no destination has; 0 when all are taken.
inline int free_destination(const NetSettings& net) {
    for (int id = 1; id <= static_cast<int>(kMaxDestinations); ++id) {
        bool taken = false;
        for (const NetDestination& item : net.destinations) {
            taken = taken || item.id == id;
        }
        if (!taken) {
            return id;
        }
    }
    return 0;
}

// What is wrong, in the words of the screen; Text::count: nothing this screen can tell.
inline Text net_problem(const NetSettings& net) {
    for (std::size_t i = 0; i < net.inputs.size(); ++i) {
        const NetInput& input = net.inputs[i];
        if (!net.zmq_enabled) return Text::dn_e_zmq;
        if (input.subchannel < 0 || input.subchannel > 63) return Text::dn_e_subch;
        if (!net_ipv4(input.address)) return Text::dn_e_address;
        if (!net_port(input.port)) return Text::dn_e_port;
        for (std::size_t j = 0; j < i; ++j) {
            if (net.inputs[j].subchannel == input.subchannel) return Text::dn_e_subch;
            if (net.inputs[j].port == input.port) return Text::dn_e_repeated;
        }
    }
    for (const NetDestination& item : net.destinations) {
        if (!net_ipv4(item.address)) return Text::dn_e_address;
        if (!net_port(item.port)) return Text::dn_e_port;
        if (item.fec >= 0 && (item.tcp || !item.pft || item.fec > kMaxFec)) return Text::dn_e_fec;
    }
    return Text::count;
}

// An order that only switches off and takes away: the stations take it even with the function switched off.
inline bool net_turns_off(const NetSettings& net) { return !net.zmq_enabled && !net.watch_multiplex && net.destinations.empty(); }

// The object sent. `inputs` only for the DAB chain: the stations refuse them (`use_station`).
inline std::string net_literal(const NetSettings& net, bool with_inputs) {
    const auto flag = [](bool on) { return std::string(on ? "true" : "false"); };
    std::string out = "{\"zmq_enabled\":" + flag(net.zmq_enabled) + ",\"watch_multiplex\":" + flag(net.watch_multiplex);
    if (with_inputs) {
        out += ",\"inputs\":[";
        for (std::size_t i = 0; i < net.inputs.size(); ++i) {
            const NetInput& input = net.inputs[i];
            out += std::string(i == 0 ? "" : ",") + "{\"subchannel\":" + std::to_string(input.subchannel) +
                   ",\"address\":" + json::quote(input.address) + ",\"port\":" + std::to_string(input.port) + "}";
        }
        out += "]";
    }
    out += ",\"destinations\":[";
    for (std::size_t i = 0; i < net.destinations.size(); ++i) {
        const NetDestination& item = net.destinations[i];
        out += std::string(i == 0 ? "" : ",") + "{\"id\":" + std::to_string(item.id) + ",\"kind\":\"" + (item.tcp ? "tcp" : "udp") +
               "\",\"address\":" + json::quote(item.address) + ",\"port\":" + std::to_string(item.port) +
               ",\"pft\":" + flag(item.pft && !item.tcp) +
               ",\"fec\":" + (item.tcp || !item.pft || item.fec < 0 ? std::string("null") : std::to_string(item.fec)) +
               ",\"enabled\":" + flag(item.enabled) + "}";
    }
    return out + "]}";
}

// "UDP 192.0.2.10:12000  PFT  FEC 2": the one line a destination is shown with.
inline std::string net_destination_line(const NetDestination& item) {
    std::string out = std::string(item.tcp ? "TCP " : "UDP ") + item.address + ":" + std::to_string(item.port);
    if (!item.tcp && item.pft) {
        out += "  PFT";
        if (item.fec >= 0) {
            out += "  FEC " + std::to_string(item.fec);
        }
    }
    return out;
}

// The object of the settings; nothing when there is none (a service that does not report them).
inline std::optional<NetSettings> parse_net(const json::Value* object) {
    using Kind = json::Value::Kind;
    if (object == nullptr || object->kind != Kind::Object) {
        return std::nullopt;
    }
    const auto number = [](const json::Value& item, std::string_view key, int otherwise) {
        const json::Value* value = detail::member(&item, key, Kind::Number);
        return value != nullptr && value->number >= 0 && value->number <= 100000 ? static_cast<int>(value->number) : otherwise;
    };
    NetSettings out;
    out.zmq_enabled = detail::flag_of(object, "zmq_enabled") == Flag::Yes;
    out.watch_multiplex = detail::flag_of(object, "watch_multiplex") == Flag::Yes;
    if (const json::Value* inputs = detail::member(object, "inputs", Kind::Array)) {
        for (const json::Value& item : inputs->items) {
            if (item.kind == Kind::Object && out.inputs.size() < kMaxZmqInputs) {
                out.inputs.push_back({number(item, "subchannel", 0), shown_text(item.string_at("address"), 15), number(item, "port", 0)});
            }
        }
    }
    if (const json::Value* list = detail::member(object, "destinations", Kind::Array)) {
        for (const json::Value& item : list->items) {
            if (item.kind != Kind::Object || out.destinations.size() >= kMaxDestinations) {
                continue;
            }
            NetDestination one;
            one.id = number(item, "id", 0);
            one.tcp = item.string_at("kind") == "tcp";
            one.address = shown_text(item.string_at("address"), 15);
            one.port = number(item, "port", 0);
            one.pft = detail::flag_of(&item, "pft") == Flag::Yes;
            one.fec = number(item, "fec", -1);
            one.enabled = detail::flag_of(&item, "enabled") == Flag::Yes;
            out.destinations.push_back(std::move(one));
        }
    }
    return out;
}

// ---- the DAB chain service ----

// What GET /api/v1/dab/multiplex and the chain of GET /api/v1/telemetry/dab say about applying network settings.
struct ChainNetworkView {
    bool loaded = false;   // the server answered
    bool enabled = false;  // it is set up to apply a configuration
    bool can_apply = false;
    bool takes_network = false;
    std::string state;  // pending, applying, applied, rejected, rolled_back, no_answer; idle or empty
    std::string detail;
    std::optional<NetSettings> in_use;  // nothing from a service that does not write it
};

inline ChainNetworkView parse_chain_network(std::string_view multiplex, std::string_view telemetry) {
    using Kind = json::Value::Kind;
    ChainNetworkView out;
    const auto doc = json::parse(multiplex);
    const json::Value* data = detail::data_of(doc);
    if (data == nullptr || detail::member(data, "enabled", Kind::Boolean) == nullptr) {
        return out;
    }
    out.loaded = true;
    out.enabled = detail::flag_of(data, "enabled") == Flag::Yes;
    out.can_apply = detail::flag_of(data, "can_apply") == Flag::Yes;
    out.takes_network = detail::flag_of(data, "takes_network") == Flag::Yes;
    out.state = shown_text(data->string_at("state"), 24);
    out.detail = shown_text(data->string_at("detail"), 120);
    const auto dab = json::parse(telemetry);
    const json::Value* chain = detail::member(detail::data_of(dab), "chain", Kind::Object);
    // figures of a link that is not ok are not the settings in use
    if (chain != nullptr && chain->string_at("link") == "ok") {
        out.in_use = parse_net(detail::member(chain, "network", Kind::Object));
    }
    return out;
}

// The words for what became of an order; Text::count for a state with nothing to say.
inline Text chain_order_text(std::string_view state) {
    if (state == "pending" || state == "applying") return Text::dn_s_applying;
    if (state == "applied") return Text::dn_s_applied;
    if (state == "rejected") return Text::dn_s_rejected;
    if (state == "rolled_back") return Text::dn_s_rolled_back;
    if (state == "no_answer") return Text::dn_s_no_answer;
    return Text::count;
}

// The command of /api/v1 that hands the network settings to the DAB chain; the multiplex in use stays.
inline std::string chain_network_body(const NetSettings& net, std::string_view command_id, std::string_view actor, std::string_view time) {
    return "{\"command_id\":" + json::quote(command_id) + ",\"actor\":" + json::quote(actor) +
           ",\"target\":\"multiplex\",\"action\":\"multiplex.apply\",\"timestamp_utc\":" +
           json::quote(time.empty() ? std::string_view("1970-01-01T00:00:00Z") : time) +
           ",\"parameters\":{\"network\":" + net_literal(net, true) + ",\"confirm\":true}}";
}

// ---- the external encoder of a station ----

struct ExternalEncoder {
    std::string kind;  // zmq, tcp or udp; empty: off
    std::string address = "127.0.0.1";
    int port = 9201;
};

// "zmq:127.0.0.1:9201" taken apart; anything else reads as off.
inline ExternalEncoder parse_external(std::string_view text) {
    ExternalEncoder out;
    const std::size_t first = text.find(':');
    const std::size_t last = text.rfind(':');
    if (first == std::string_view::npos || last == first) {
        return out;
    }
    const std::string_view kind = text.substr(0, first);
    if (kind != "zmq" && kind != "tcp" && kind != "udp") {
        return out;
    }
    int port = 0;
    for (const char c : text.substr(last + 1)) {
        if (c < '0' || c > '9' || port > 100000) {
            return out;
        }
        port = port * 10 + (c - '0');
    }
    out.kind = kind;
    out.address = std::string(text.substr(first + 1, last - first - 1));
    out.port = port;
    return out;
}

// As the station takes it; empty for off.
inline std::string external_literal(const ExternalEncoder& external) {
    return external.kind.empty() ? std::string() : external.kind + ":" + external.address + ":" + std::to_string(external.port);
}

inline const char* external_name(std::string_view kind) {
    return kind == "zmq" ? "ZeroMQ" : (kind == "tcp" ? "TCP (EDI)" : "UDP (EDI)");
}

}  // namespace synwave::hmi
