// NEXUSWAVE-FIRMWARE - host tests of the MQTT link of a node: settings of the broker, orders and telemetry.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "mqtt_link.hpp"
#include "node_config.hpp"
#include "node_link.hpp"

using namespace nexuswave;

namespace {

int failures = 0;
#define CHECK(x)                                              \
    do {                                                      \
        if (!(x)) {                                           \
            std::printf("FAIL line %d: %s\n", __LINE__, #x);  \
            ++failures;                                       \
        }                                                     \
    } while (false)

struct MemoryStore : MqttLinkStore {
    std::map<std::string, std::string> values;
    std::string load(const char* key) override { return values.count(key) != 0 ? values[key] : std::string(); }
    bool save(const char* key, const std::string& value) override {
        if (value.empty()) values.erase(key);
        else values[key] = value;
        return true;
    }
};

struct Sent {
    std::string topic;
    std::string payload;
    bool retain;
};

struct Recorder : LinkClient {
    std::vector<Sent> sent;
    bool publish(const std::string& topic, const std::string& payload, int, bool retain) override {
        sent.push_back({topic, payload, retain});
        return true;
    }
};

struct App : NodeApp {
    int handled = 0;
    bool restartable = true;
    std::vector<std::string> capabilities() override { return {"thing.do"}; }
    bool may_restart() override { return restartable; }
    bool handle(const NodeOrder& order, std::vector<NodeAnswer>& answers) override {
        if (order.name != "thing.do" && order.name != "transmitter.start") return false;
        ++handled;
        answers = {{"ack", ""}, {"done", ""}};
        return true;
    }
};

constexpr std::uint64_t kNow = 1800000000000ULL;

std::string order(const std::string& id, const std::string& name, std::uint64_t expires = kNow + 1000,
                  const std::string& destination = "node-1", const std::string& source = "nexuswave-server") {
    return "{\"schema_version\":\"0.0.1\",\"msg_type\":\"node.command\",\"msg_id\":\"" + id + "\",\"timestamp_ms\":1,\"source\":\"" +
           source + "\",\"destination\":\"" + destination + "\",\"expires_ms\":" + std::to_string(expires) +
           ",\"payload\":{\"request_id\":\"" + id + "\",\"name\":\"" + name + "\",\"expires_ms\":" + std::to_string(expires) + "}}";
}

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

void test_json() {
    Json value;
    CHECK(parse_json(" {\"a\":[1,-2.5e3,true,null],\"b\":\"x\\n\\u00e9\\ud83d\\ude00\"} ", value));
    CHECK(value.string_of("b") != nullptr && *value.string_of("b") == "x\n\xc3\xa9\xf0\x9f\x98\x80");
    CHECK(value.member("a")->items.size() == 4 && value.member("a")->items[0]->whole() == 1U);
    CHECK(!value.member("a")->items[1]->whole().has_value());
    for (const char* bad : {"", "{", "{}x", "{\"a\":1,\"a\":2}", "[1,]", "{\"a\" 1}", "\"\\x\"", "\"\n\"", "01", "1.", "tru",
                            "\"\\ud800\"", "\"\\u0000\"", "[[[[[[[[[[[[1]]]]]]]]]]]]"}) {
        CHECK(!parse_json(bad, value));
    }
    std::string many = "[1";
    for (int i = 0; i < 400; ++i) many += ",1";
    CHECK(!parse_json(many + "]", value));
}

void test_secure_by_default() {
    MemoryStore store;
    MqttLinkConsole console(store);
    std::string answer;
    CHECK(mqtt_link_refusal("mqtts://broker", load_mqtt_link(store)) != nullptr);  // no account
    CHECK(mqtt_link_refusal("mqtt://broker", load_mqtt_link(store)) != nullptr);
    CHECK(mqtt_link_refusal("http://broker", load_mqtt_link(store)) != nullptr);
    CHECK(console.handle("mqtt user node-1", answer));
    CHECK(mqtt_link_refusal("mqtts://broker", load_mqtt_link(store)) != nullptr);  // no password
    CHECK(console.handle("mqtt password s3cret", answer));
    CHECK(mqtt_link_refusal("mqtts://broker", load_mqtt_link(store)) == nullptr);
    CHECK(mqtt_link_refusal("mqtt://broker", load_mqtt_link(store)) != nullptr);
    CHECK(console.handle("mqtt show", answer) && !has(answer, "s3cret") && has(answer, "password=set"));
    CHECK(console.handle("mqtt plaintext 1", answer));
    CHECK(mqtt_link_refusal("mqtt://broker", load_mqtt_link(store)) == nullptr);
    CHECK(console.handle("mqtt user", answer) && console.handle("mqtt password", answer));
    CHECK(mqtt_link_refusal("mqtts://broker", load_mqtt_link(store)) != nullptr);
    CHECK(console.handle("mqtt anonymous 1", answer));
    CHECK(mqtt_link_refusal("mqtts://broker", load_mqtt_link(store)) == nullptr);
    Settings settings;
    CHECK(settings.ntp_server.empty() && settings.set("ntp_server", "time.lan") && !settings.set("ntp_server", "a b"));
    CHECK(link_node_id_is_valid("rds-1") && !link_node_id_is_valid("Rds") && !link_node_id_is_valid("a_b") &&
          !link_node_id_is_valid("-a") && !link_node_id_is_valid(""));
}

void test_orders() {
    Recorder client;
    App app;
    NodeLink link("node-1", client, app);
    const std::string topic = "nexuswave/node-1/node/command";
    CHECK(link.command_topic() == topic);
    const auto say = [&](const std::string& data, bool retained = false, const std::string& where = "nexuswave/node-1/node/command") {
        client.sent.clear();
        return link.on_message(where, data, retained, 5000, kNow);
    };

    CHECK(say(order("a1", "thing.do")) == OrderOutcome::kHandled && app.handled == 1 && client.sent.size() == 2);
    CHECK(client.sent[0].topic == "nexuswave/node-1/node/command/result" && !client.sent[0].retain);
    CHECK(has(client.sent[0].payload, "\"correlation_id\":\"a1\",\"result\":\"ack\""));
    CHECK(has(client.sent[1].payload, "\"result\":\"done\""));
    Json sent;
    CHECK(parse_json(client.sent[0].payload, sent) && *sent.string_of("source") == "node-1");
    // The same order again is answered again and not carried out again.
    CHECK(say(order("a1", "thing.do")) == OrderOutcome::kRepeated && app.handled == 1 && client.sent.size() == 2);

    // Not an order for this node: nothing is done and nothing is said.
    CHECK(say(order("b1", "thing.do"), true) == OrderOutcome::kIgnored && client.sent.empty());
    CHECK(say(order("b2", "thing.do"), false, "nexuswave/node-2/node/command") == OrderOutcome::kIgnored);
    CHECK(say(order("b3", "thing.do", kNow + 1000, "node-2")) == OrderOutcome::kIgnored);
    CHECK(say(order("b4", "thing.do", kNow + 1000, "node-1", "somebody")) == OrderOutcome::kIgnored);
    CHECK(say("not json") == OrderOutcome::kIgnored);
    CHECK(say(order("b5 bad", "thing.do")) == OrderOutcome::kIgnored);
    CHECK(say(order("b6", "thing.do") + std::string(kMaxOrderBytes, ' ')) == OrderOutcome::kIgnored);
    CHECK(app.handled == 1 && client.sent.empty());

    CHECK(say(order("c1", "thing.do", kNow)) == OrderOutcome::kRefused && has(client.sent[0].payload, "expired"));
    CHECK(say(order("c2", "transmitter.stop")) == OrderOutcome::kRefused && has(client.sent[0].payload, "unsupported_order"));
    CHECK(say("{\"schema_version\":\"0.0.1\",\"msg_type\":\"node.command\",\"source\":\"nexuswave-server\",\"destination\":"
              "\"node-1\",\"payload\":{\"request_id\":\"c3\",\"name\":\"thing.do\"}}") == OrderOutcome::kRefused);
    CHECK(has(client.sent[0].payload, "invalid_order") && app.handled == 1);

    // Without a clock an order that would switch RF on is refused before the node sees it.
    client.sent.clear();
    CHECK(link.on_message(topic, order("d1", "transmitter.start"), false, 5000, std::nullopt) == OrderOutcome::kRefused);
    CHECK(has(client.sent[0].payload, "no_clock") && app.handled == 1);

    CHECK(say(order("e1", "identify")) == OrderOutcome::kHandled && !link.take_restart());
    app.restartable = false;
    CHECK(say(order("e2", "restart")) == OrderOutcome::kRefused && !link.take_restart());
    app.restartable = true;
    CHECK(say(order("e3", "restart")) == OrderOutcome::kHandled && link.take_restart() && !link.take_restart());
    CHECK(say(order("e3", "restart")) == OrderOutcome::kRepeated && !link.take_restart());

    // A node without anything of its own takes the common orders only.
    NodeApp common;
    NodeLink plain("node-1", client, common);
    client.sent.clear();
    CHECK(plain.on_message(topic, order("f1", "transmitter.start"), false, 1, kNow) == OrderOutcome::kRefused);
    CHECK(has(client.sent[0].payload, "unsupported_order"));
}

void test_telemetry() {
    Recorder client;
    App app;
    NodeLink link("node-1", client, app);
    link.on_connected(100, std::nullopt);
    CHECK(client.sent.size() == 3);
    CHECK(client.sent[0].topic == "nexuswave/node-1/node/capabilities/report" && has(client.sent[0].payload, "thing.do"));
    CHECK(client.sent[1].topic == "nexuswave/node-1/state/heartbeat" && has(client.sent[1].payload, "\"timestamp_ms\":100,"));
    CHECK(client.sent[2].topic == "nexuswave/node-1/node/health/report" && has(client.sent[2].payload, "\"status\":\"ok\""));
    client.sent.clear();
    link.tick(1100, kNow);
    CHECK(client.sent.empty());  // nothing is due yet
    link.tick(100 + kHeartbeatMs, kNow);
    CHECK(client.sent.size() == 1 && client.sent[0].topic == "nexuswave/node-1/state/heartbeat");
    client.sent.clear();
    link.set_health(Health::kDegraded);
    link.tick(100 + kHealthMs, kNow);
    CHECK(client.sent.size() == 2 && has(client.sent[1].payload, "degraded") && has(client.sent[1].payload, std::to_string(kNow)));
    NodeWithout idle("no_input");
    NodeLink quiet("node-1", client, idle);
    client.sent.clear();
    quiet.on_connected(1, kNow);
    CHECK(client.sent.size() == 3 && has(client.sent[2].payload, "\"messages\":[\"no_input\"]"));
}

}  // namespace

int main() {
    test_json();
    test_secure_by_default();
    test_orders();
    test_telemetry();
    if (failures == 0) std::printf("node link tests passed\n");
    return failures == 0 ? 0 : 1;
}
