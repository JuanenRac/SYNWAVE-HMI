// =============================================================================
// SYNWAVE - tests/test_dab_network.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The network settings of a DAB multiplex and the external encoder of a station: read from made-up answers in the
// shape of SYNWAVE-SERVER, checked before they are offered and written as the server takes them.
#include <cstdio>
#include <string>

#include "dab_network.hpp"
#include "streams.hpp"

using namespace synwave::hmi;

static int g_failures = 0;
#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++g_failures;                                                       \
        }                                                                       \
    } while (false)

static std::string answer(const std::string& data) { return "{\"status\":\"ok\",\"data\":" + data + "}"; }

static const char* kNetwork =
    R"({"zmq_enabled":true,"watch_multiplex":false,"inputs":[{"subchannel":1,"address":"127.0.0.1","port":9201}],
"destinations":[{"id":1,"kind":"udp","address":"192.0.2.10","port":12000,"pft":true,"fec":2,"enabled":true},
{"id":2,"kind":"tcp","address":"192.0.2.11","port":12001,"pft":false,"fec":null,"enabled":false}]})";

static void the_stations_report_what_the_multiplex_uses() {
    const StreamsView view = parse_streams(answer(std::string("{\"enabled\":true,\"switches\":{\"network\":false},\"report\":{\"network\":") + kNetwork +
                                                  ",\"external_inputs\":[\"zmq\",\"udp\",\"serial\",7],\"stations\":[{\"id\":0,\"on_air\":\"external\","
                                                  "\"external_encoder\":\"zmq:127.0.0.1:9201\",\"alarms\":[{\"code\":\"ZMQ_OFF\"},{\"code\":\"PORT_TAKEN\"}]}]}}"));
    CHECK(view.loaded && !view.switches.network && view.switches.edit);
    CHECK(view.external_inputs.size() == 2 && view.external_inputs[0] == "zmq" && view.external_inputs[1] == "udp");
    CHECK(view.network && view.network->zmq_enabled && !view.network->watch_multiplex && view.network->destinations.size() == 2);
    CHECK(view.network->destinations[0].fec == 2 && view.network->destinations[0].pft && view.network->destinations[1].tcp &&
          view.network->destinations[1].fec == -1 && !view.network->destinations[1].enabled);
    CHECK(view.stations.size() == 1 && view.stations[0].external_encoder == "zmq:127.0.0.1:9201");
    CHECK(source_text(view.stations[0].on_air) == Text::mx_f_external);
    CHECK(station_alarm_text("ZMQ_OFF") == Text::al_zmq_off && station_alarm_text("PORT_TAKEN") == Text::al_port_taken);
    // a service without these says nothing, and nothing is offered
    const StreamsView bare = parse_streams(answer("{\"enabled\":true,\"report\":{\"stations\":[{}]}}"));
    CHECK(!bare.network && bare.external_inputs.empty() && bare.switches.network && bare.stations[0].external_encoder.empty());
}

static void the_certificate_check_of_a_station_is_read() {
    const StreamsView view = parse_streams(answer("{\"enabled\":true,\"report\":{\"tls_switch\":true,\"stations\":[{\"tls_verify\":false,\"tls\":\"off\","
                                                  "\"alarms\":[{\"code\":\"CERTIFICATE\"}]},{\"tls\":\"address_only\"}]}}"));
    CHECK(view.tls_switch && !view.stations[0].tls_verify && view.stations[0].tls == "off");
    CHECK(view.stations[1].tls_verify && view.stations[1].tls == "address_only");
    CHECK(station_alarm_text("CERTIFICATE") == Text::al_certificate);
    const StreamsView bare = parse_streams(answer("{\"enabled\":true,\"report\":{\"stations\":[{}]}}"));
    CHECK(!bare.tls_switch && bare.stations[0].tls_verify && bare.stations[0].tls.empty());
}

static void what_is_written_is_what_the_server_takes() {
    const std::string source = answer(std::string("{\"network\":") + kNetwork + "}");
    const auto doc = json::parse(source);
    const std::optional<NetSettings> net = parse_net(detail::member(detail::data_of(doc), "network", json::Value::Kind::Object));
    CHECK(net.has_value());
    const std::string stations = net_literal(*net, false);
    CHECK(stations.find("inputs") == std::string::npos);
    CHECK(stations ==
          "{\"zmq_enabled\":true,\"watch_multiplex\":false,\"destinations\":[{\"id\":1,\"kind\":\"udp\",\"address\":\"192.0.2.10\","
          "\"port\":12000,\"pft\":true,\"fec\":2,\"enabled\":true},{\"id\":2,\"kind\":\"tcp\",\"address\":\"192.0.2.11\",\"port\":12001,"
          "\"pft\":false,\"fec\":null,\"enabled\":false}]}");
    CHECK(net_literal(*net, true).find("\"inputs\":[{\"subchannel\":1,\"address\":\"127.0.0.1\",\"port\":9201}]") != std::string::npos);
    CHECK(net_destination_line(net->destinations[0]) == "UDP 192.0.2.10:12000  PFT  FEC 2");
    const std::string body = chain_network_body(*net, "c1", "eva", "2030-01-02T10:15:00Z");
    const auto sent = json::parse(body);
    CHECK(sent && sent->string_at("action") == "multiplex.apply" && sent->string_at("target") == "multiplex");
    CHECK(body.find("\"parameters\":{\"network\":{") != std::string::npos && body.find("\"confirm\":true") != std::string::npos);
    // nothing on: only switches off and takes away
    CHECK(net_turns_off(NetSettings()) && !net_turns_off(*net));
    CHECK(free_destination(*net) == 3 && free_destination(NetSettings()) == 1);
}

static void what_would_be_refused_is_said_first() {
    CHECK(net_ipv4("0.0.0.0") && net_ipv4("239.0.0.1") && net_ipv4("255.255.255.255"));
    CHECK(!net_ipv4("") && !net_ipv4("1.2.3") && !net_ipv4("1.2.3.4.5") && !net_ipv4("256.0.0.1") && !net_ipv4("01.0.0.1") &&
          !net_ipv4("a.b.c.d") && !net_ipv4("1.2.3.4 ") && !net_ipv4("1..3.4"));
    NetSettings net;
    CHECK(net_problem(net) == Text::count);
    net.destinations.push_back({1, false, "192.0.2.1", 0, false, -1, false});
    CHECK(net_problem(net) == Text::dn_e_port);
    net.destinations[0].port = 12000;
    net.destinations[0].address = "radio.example";
    CHECK(net_problem(net) == Text::dn_e_address);
    net.destinations[0].address = "192.0.2.1";
    net.destinations[0].fec = 2;
    CHECK(net_problem(net) == Text::dn_e_fec);
    net.destinations[0].pft = true;
    CHECK(net_problem(net) == Text::count);
    net.inputs.push_back({1, "127.0.0.1", 9201});
    CHECK(net_problem(net) == Text::dn_e_zmq);
    net.zmq_enabled = true;
    CHECK(net_problem(net) == Text::count);
    net.inputs.push_back({2, "127.0.0.1", 9201});
    CHECK(net_problem(net) == Text::dn_e_repeated);
    net.inputs[1] = {1, "127.0.0.1", 9202};
    CHECK(net_problem(net) == Text::dn_e_subch);
    net.inputs[1] = {64, "127.0.0.1", 9202};
    CHECK(net_problem(net) == Text::dn_e_subch);
}

static void the_chain_says_what_became_of_an_order() {
    const std::string view = answer(R"({"enabled":true,"can_apply":true,"takes_network":true,"state":"rolled_back","detail":"the multiplexer did not start"})");
    const std::string telemetry = answer(std::string("{\"channels\":[],\"chain\":{\"link\":\"ok\",\"network\":") + kNetwork + "}}");
    const ChainNetworkView chain = parse_chain_network(view, telemetry);
    CHECK(chain.loaded && chain.enabled && chain.can_apply && chain.takes_network && chain.in_use && chain.in_use->inputs.size() == 1);
    CHECK(chain_order_text(chain.state) == Text::dn_s_rolled_back && chain_order_text("idle") == Text::count);
    CHECK(chain_order_text("pending") == Text::dn_s_applying && chain_order_text("no_answer") == Text::dn_s_no_answer);
    // old figures of a chain that stopped talking are not the settings in use
    const ChainNetworkView stale = parse_chain_network(view, answer("{\"chain\":{\"link\":\"stale\",\"network\":{}}}"));
    CHECK(stale.loaded && !stale.in_use);
    const ChainNetworkView off = parse_chain_network(answer("{\"enabled\":false}"), "");
    CHECK(off.loaded && !off.enabled && !off.can_apply && !off.takes_network && !off.in_use);
    CHECK(!parse_chain_network("", "").loaded && !parse_chain_network("{\"status\":\"error\"}", "").loaded);
}

static void an_external_encoder_is_written_as_the_station_takes_it() {
    const ExternalEncoder one = parse_external("udp:192.0.2.5:9300");
    CHECK(one.kind == "udp" && one.address == "192.0.2.5" && one.port == 9300 && external_literal(one) == "udp:192.0.2.5:9300");
    CHECK(parse_external("").kind.empty() && external_literal(parse_external("")).empty());
    CHECK(parse_external("serial:1:2").kind.empty() && parse_external("zmq:1").kind.empty() && parse_external("zmq:a:b").kind.empty());
}

int main() {
    the_stations_report_what_the_multiplex_uses();
    the_certificate_check_of_a_station_is_read();
    what_is_written_is_what_the_server_takes();
    what_would_be_refused_is_said_first();
    the_chain_says_what_became_of_an_order();
    an_external_encoder_is_written_as_the_station_takes_it();
    std::printf("DAB_NETWORK=%s\n", g_failures == 0 ? "PASS" : "FAIL");
    return g_failures == 0 ? 0 : 1;
}
