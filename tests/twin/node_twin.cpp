// NEXUSWAVE-FIRMWARE - a node on a PC, joined to a real MQTT broker with libmosquitto. Simulated: it has no hardware.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Uses the settings rules and the link of the common base, as the firmware does. The account and the authority come from
// the environment: NX_USER, NX_PASSWORD, NX_CA (a file). With NX_READINGS set to a period in milliseconds it also
// publishes made up readings, marked as simulated, and the status of an invented chain, to try the topics on a broker.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

#include <mosquitto.h>

#include "mqtt_link.hpp"
#include "node_link.hpp"

using namespace nexuswave;

namespace {

std::string env(const char* name) {
    const char* value = std::getenv(name);
    return value != nullptr ? value : "";
}

std::uint64_t ms(std::chrono::steady_clock::duration span) {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(span).count());
}

struct Client : LinkClient {
    mosquitto* handle = nullptr;
    bool publish(const std::string& topic, const std::string& payload, int qos, bool retain) override {
        return mosquitto_publish(handle, nullptr, topic.c_str(), static_cast<int>(payload.size()), payload.data(), qos, retain) ==
               MOSQ_ERR_SUCCESS;
    }
};

struct SimulatedApp : NodeApp {
    bool readings(NodeReadings& out) override {
        out = {"audio.mpx.status", {{"level_dbfs", -12.5}, {"clock_drift_ppm", 3.0}}, true};
        return true;
    }
    std::string chain_status(const std::string& node_id, std::uint64_t now_ms) override {
        return "{\"node_id\":" + json_string(node_id) +
               ",\"level_dbfs\":-12.5,\"clock_drift_ppm\":3,\"rtp\":{\"received\":0,\"lost\":0,\"reordered\":0},"
               "\"peak_limiter\":{\"enabled\":false,\"active\":false},\"rds\":{\"pi\":\"0000\",\"ps\":\"SIM\"},"
               "\"updated_ms\":" + std::to_string(now_ms) + "}";
    }
};

struct Twin {
    Client client;
    SimulatedApp app;
    NodeLink link;
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    explicit Twin(const std::string& node_id) : link(node_id, client, app) {}
    std::uint64_t uptime() const { return ms(std::chrono::steady_clock::now() - start); }
    static std::uint64_t now() { return ms(std::chrono::system_clock::now().time_since_epoch()); }
};

void on_connect(mosquitto* handle, void* self, int code) {
    Twin& twin = *static_cast<Twin*>(self);
    std::printf("connect %d\n", code);
    if (code != 0) return;
    mosquitto_subscribe(handle, nullptr, twin.link.command_topic().c_str(), 1);
}

void on_subscribe(mosquitto*, void* self, int, int, const int*) {
    Twin& twin = *static_cast<Twin*>(self);
    twin.link.on_connected(twin.uptime(), Twin::now());
}

void on_message(mosquitto*, void* self, const mosquitto_message* message) {
    Twin& twin = *static_cast<Twin*>(self);
    const std::string data(static_cast<const char*>(message->payload), static_cast<std::size_t>(message->payloadlen));
    twin.link.on_message(message->topic, data, message->retain, twin.uptime(), Twin::now());
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        std::fprintf(stderr, "node_twin <node_id> <mqtts|mqtt> <port>\n");
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    const std::string node_id = argv[1];
    const std::string uri = std::string(argv[2]) + "://127.0.0.1:" + argv[3];
    MqttLinkSettings security;
    security.user = env("NX_USER");
    security.password = env("NX_PASSWORD");
    const std::string ca = env("NX_CA");
    if (!ca.empty()) security.ca = "set";
    if (const char* refusal = mqtt_link_refusal(uri, security)) {
        std::printf("refused %s\n", refusal);
        return 3;
    }
    mosquitto_lib_init();
    Twin twin(node_id);
    security.readings_ms = mqtt_readings_period(env("NX_READINGS"));
    twin.link.set_readings_period(security.readings_ms);
    twin.client.handle = mosquitto_new(node_id.c_str(), true, &twin);
    if (twin.client.handle == nullptr) return 1;
    if (!security.user.empty()) mosquitto_username_pw_set(twin.client.handle, security.user.c_str(), security.password.c_str());
    if (uri.rfind("mqtts://", 0) == 0 &&
        mosquitto_tls_set(twin.client.handle, ca.c_str(), nullptr, nullptr, nullptr, nullptr) != MOSQ_ERR_SUCCESS) {
        return 1;
    }
    mosquitto_connect_callback_set(twin.client.handle, on_connect);
    mosquitto_subscribe_callback_set(twin.client.handle, on_subscribe);
    mosquitto_message_callback_set(twin.client.handle, on_message);
    if (mosquitto_connect(twin.client.handle, "127.0.0.1", std::atoi(argv[3]), 30) != MOSQ_ERR_SUCCESS) {
        std::printf("no connection\n");
        return 1;
    }
    for (;;) {
        if (mosquitto_loop(twin.client.handle, 100, 1) != MOSQ_ERR_SUCCESS) {
            std::printf("link lost\n");
            return 1;
        }
        twin.link.tick(twin.uptime(), Twin::now());
        if (twin.link.take_restart()) std::printf("restart\n");
    }
}
