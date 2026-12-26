// NEXUSWAVE-FIRMWARE - host tests of the MQTT link of a node: settings of the broker, orders and telemetry.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include "mqtt_link.hpp"
#include "node_config.hpp"
#include "node_link.hpp"
#include "console.hpp"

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
    int qos;
};

struct Recorder : LinkClient {
    std::vector<Sent> sent;
    bool publish(const std::string& topic, const std::string& payload, int qos, bool retain) override {
        sent.push_back({topic, payload, retain, qos});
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

struct Measuring : NodeApp {
    NodeReadings found{"audio.mpx.status", {{"level_dbfs", -12.5}, {"rtp_loss_percent", 0.25}}};
    std::string status = "{\"node_id\":\"node-1\"}";
    bool readings(NodeReadings& out) override {
        out = found;
        return !found.metrics.empty();
    }
    std::string chain_status(const std::string&, std::uint64_t) override { return status; }
};

void test_readings() {
    Recorder client;
    Measuring app;
    NodeLink link("node-1", client, app);
    // The heartbeat and health reports of the same tick are not the subject here.
    const auto tick = [&](std::uint64_t uptime_ms, std::optional<std::uint64_t> now_ms) {
        link.tick(uptime_ms, now_ms);
        for (std::size_t i = client.sent.size(); i-- > 0;) {
            const std::string& where = client.sent[i].topic;
            if (has(where, "/state/") || has(where, "/node/")) client.sent.erase(client.sent.begin() + static_cast<std::ptrdiff_t>(i));
        }
    };
    tick(5000, kNow);
    CHECK(client.sent.empty());  // off by default
    CHECK(!link.set_readings_period(999) && !link.set_readings_period(60001) && link.set_readings_period(2000));
    tick(6000, kNow);
    CHECK(client.sent.size() == 2);
    CHECK(client.sent[0].topic == "nexuswave/node-1/audio/mpx/status" && client.sent[0].qos == 0 && !client.sent[0].retain);
    CHECK(has(client.sent[0].payload, "\"msg_type\":\"audio.mpx.status\""));
    CHECK(has(client.sent[0].payload,
              "\"payload\":{\"node_id\":\"node-1\",\"metrics\":{\"level_dbfs\":-12.5,\"rtp_loss_percent\":0.25}}}"));
    CHECK(client.sent[1].topic == "nexuswave/node-1/chain" && client.sent[1].qos == 1 && client.sent[1].retain);
    CHECK(client.sent[1].payload == app.status);
    Json sent;
    CHECK(parse_json(client.sent[0].payload, sent));
    client.sent.clear();
    tick(7000, kNow);
    CHECK(client.sent.empty());  // the period has not passed

    // Without a clock the status has no date: only the telemetry goes out.
    tick(8000, std::nullopt);
    CHECK(client.sent.size() == 1 && client.sent[0].topic == "nexuswave/node-1/audio/mpx/status");

    // What is not a measurement is left out, and a simulated one says so.
    client.sent.clear();
    app.found = {"audio.mpx.status", {{"Bad", 1.0}, {"nan", std::nan("")}, {"inf", std::numeric_limits<double>::infinity()}, {"ok", 1.0}}, true};
    app.status.assign(kMaxChainBytes + 1, ' ');
    tick(10000, kNow);
    CHECK(client.sent.size() == 1 && has(client.sent[0].payload, "\"metrics\":{\"ok\":1},\"simulated\":true}"));

    // Nothing measured, nothing said.
    client.sent.clear();
    app.found = {"audio.mpx.status", {}};
    app.status.clear();
    tick(12000, kNow);
    app.found = {"node.command", {{"ok", 1.0}}};
    tick(14000, kNow);
    app.found = {"audio.mpx.status", {{"ok", 1.0}}};
    CHECK(link.set_readings_period(0));
    tick(16000, kNow);
    CHECK(client.sent.empty());

    MemoryStore store;
    MqttLinkConsole console(store);
    std::string answer;
    CHECK(load_mqtt_link(store).readings_ms == 0);
    CHECK(console.handle("mqtt readings 1000", answer) && load_mqtt_link(store).readings_ms == 1000);
    CHECK(console.handle("mqtt show", answer) && has(answer, "readings=1000"));
    CHECK(console.handle("mqtt readings 500", answer) && load_mqtt_link(store).readings_ms == 1000);
    CHECK(console.handle("mqtt readings 0", answer) && load_mqtt_link(store).readings_ms == 0);
    store.values["readings"] = "nonsense";
    CHECK(load_mqtt_link(store).readings_ms == 0);
}

struct Alarming : NodeApp {
    std::vector<NodeAlarm> found{{"swr_high", "critical", "Simulated: SWR 3.2", false}};
    std::vector<NodeAlarm> alarms() override { return found; }
};

void test_alarms() {
    Recorder client;
    Alarming app;
    NodeLink link("node-1", client, app);
    const auto events = [&client] {
        std::vector<std::string> out;
        for (const Sent& sent : client.sent) {
            if (sent.topic == "nexuswave/node-1/node/alarm/event") out.push_back(sent.payload);
        }
        client.sent.clear();
        return out;
    };
    link.tick(1000, kNow);
    CHECK(events().empty());  // nothing is said of an alarm that was never raised
    link.on_connected(2000, kNow);
    std::vector<std::string> sent = events();
    CHECK(sent.size() == 1 && has(sent[0], "\"active\":false"));  // after a connection the present state is given
    app.found[0].active = true;
    link.tick(3000, kNow);
    sent = events();
    CHECK(sent.size() == 1 && has(sent[0], "\"payload\":{\"code\":\"swr_high\",\"severity\":\"critical\",\"active\":true,\"message\":\"Simulated: SWR 3.2\"}"));
    link.tick(4000, kNow);
    CHECK(events().empty());
    app.found[0].active = false;
    link.tick(5000, kNow);
    sent = events();
    CHECK(sent.size() == 1 && has(sent[0], "\"active\":false"));
    app.found = {{"Bad code", "critical", "", true}, {"ok_code", "urgent", "", true}};
    link.tick(6000, kNow);
    CHECK(events().empty());
}

struct Bench : NodeApp {
    PanelView shown;
    std::string mode = "off";
    std::vector<std::string> modes;
    bool panel_view(PanelView& out) override {
        out = shown;
        return !shown.readings.empty();
    }
    std::vector<std::string> sim_modes() override { return modes; }
    std::string sim_mode() override { return mode; }
    bool set_sim(const std::string& wanted) override {
        for (const std::string& known : modes) {
            if (known == wanted) {
                mode = wanted;
                return true;
            }
        }
        return false;
    }
};

void test_serial_commands_of_any_node() {
    Bench app;
    std::string answer;
    CHECK(app_command("readings", app, answer) && has(answer, "no readings"));
    CHECK(app_command("sim normal", app, answer) && has(answer, "no simulation"));
    CHECK(!app_command("simulate", app, answer) && !app_command("reading", app, answer));
    app.shown = {{{"path_a", "down", "alarm"}, {"level_dbfs", "-6.0", ""}}, false};
    CHECK(app_command("readings", app, answer) && answer == "path_a=down [alarm]\nlevel_dbfs=-6.0\n");
    app.shown.simulated = true;
    CHECK(app_command("readings", app, answer) && answer.rfind("SIMULATED", 0) == 0);
    app.modes = {"off", "normal"};
    CHECK(app_command("sim", app, answer) && answer == "sim=off\nsim off | normal");
    CHECK(app_command("sim hot", app, answer) && app.mode == "off" && has(answer, "off | normal"));
    CHECK(app_command("sim normal", app, answer) && app.mode == "normal" && has(answer, "SIMULATED"));
    CHECK(app_command("sim off", app, answer) && app.mode == "off" && answer == "simulation off");
}

void test_broker_state() {
    Recorder client;
    App app;
    NodeLink link("node-1", client, app);
    CHECK(link.broker().state == "waiting" && link.broker().drops == 0);
    link.on_disconnected();  // never connected: nothing was lost
    CHECK(link.broker().drops == 0);
    link.on_connected(1000, kNow);
    CHECK(link.broker().state == "connected");
    link.on_disconnected();
    link.on_disconnected();
    CHECK(link.broker().state == "waiting" && link.broker().drops == 1);
    link.on_connected(2000, kNow);
    link.on_disconnected();
    CHECK(link.broker().drops == 2);
    CHECK(BrokerState{}.state == "off");
}

}  // namespace

int main() {
    test_serial_commands_of_any_node();
    test_broker_state();
    test_alarms();
    test_json();
    test_secure_by_default();
    test_orders();
    test_telemetry();
    test_readings();
    if (failures == 0) std::printf("node link tests passed\n");
    return failures == 0 ? 0 : 1;
}
