// NEXUSWAVE-FIRMWARE - the web panel on a simulated node: passwords, sessions, refusals and settings.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdio>
#include <string>

#include "sim_platform.hpp"
#include "web_panel.hpp"

using namespace nexuswave;

#define CHECK(condition)                              \
    do {                                              \
        if (!(condition)) {                           \
            std::printf("FAIL line %d\n", __LINE__); \
            return 1;                                 \
        }                                             \
    } while (false)

static const char* kGood = "correct horse 42";

struct SimPanelStore : PanelStore {
    std::string record;
    bool fail = false;
    std::string load() override { return record; }
    bool save(const std::string& value) override {
        if (fail) return false;
        record = value;
        return true;
    }
};

struct SimHost : PanelHost {
    std::uint8_t next = 1;
    int restarts = 0;
    bool restartable = true;
    void random(std::uint8_t* out, std::size_t length) override {
        for (std::size_t i = 0; i < length; ++i) out[i] = next++;
    }
    Identity identity() override { return {"nexuswave-test", "0.1.0", "sim", "node-1"}; }
    Status status() override {
        Status now;
        now.github_updates = from_github;
        now.direct_updates = direct;
        return now;
    }
    std::string address() override { return "192.0.2.10"; }
    std::vector<std::string> health_messages() override { return {"nothing_on_chip"}; }
    std::vector<std::string> capabilities() override { return {}; }
    std::string pin_map() override { return "{\"pins\":[]}"; }
    bool may_restart() override { return restartable; }
    BrokerState link;
    BrokerState broker() override { return link; }
    std::string back = "ok";
    int reverts = 0;
    std::string revert() override {
        ++reverts;
        return back;
    }
    bool direct = false;
    bool from_github = false;
    bool looking = false;
    int looks = 0;
    bool check_github() override {
        if (looking) return false;
        looking = true;
        ++looks;
        return true;
    }
    std::string github_state() override { return looking ? "checking" : "idle"; }
    void restart() override { ++restarts; }
    std::vector<std::string> modes;
    std::string mode = "off";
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
    std::vector<PanelControl> functions;
    std::vector<PanelControl> controls() override { return functions; }
    std::string set_control(const std::string& name, const std::string& value) override {
        for (PanelControl& one : functions) {
            if (one.name != name) continue;
            if (one.kind == "switch" && value != "0" && value != "1") return "not_a_switch";
            one.value = value;
            return "";
        }
        return "unknown_control";
    }
    PanelView shown;
    bool view(PanelView& out) override {
        out = shown;
        return !shown.readings.empty();
    }
};

struct Bench {
    SimStore memory;
    ConfigStore config{memory};
    SimPanelStore store;
    SimHost host;
    WebPanel panel{config, store, host};
    PanelConsole console{config, store, host};
    std::string cookie;

    PanelResponse get(const std::string& path, std::uint64_t now = 0) { return panel.handle({"GET", path, "", cookie, ""}, now); }
    PanelResponse post(const std::string& path, const std::string& body, std::uint64_t now = 0) {
        const PanelResponse answer = panel.handle({"POST", path, "application/json", cookie, body}, now);
        if (!answer.set_cookie.empty()) cookie = answer.set_cookie.substr(0, answer.set_cookie.find(';'));
        return answer;
    }
    bool sign_in(const std::string& password = kGood, std::uint64_t now = 0) {
        return post("/api/login", "{\"password\":\"" + password + "\"}", now).status == 200;
    }
    void set_password() {
        std::string answer;
        console.handle(std::string("panel password ") + kGood, answer);
    }
};

// The simulation is switched only from a signed-in session, can be closed by a setting and is never offered without one.
static int simulation() {
    Bench bench;
    bench.host.modes = {"off", "normal"};
    bench.set_password();
    CHECK(bench.post("/api/sim", "{\"mode\":\"normal\"}").status == 401);
    CHECK(bench.host.mode == "off");
    CHECK(bench.sign_in());
    CHECK(bench.get("/api/readings").body.find("\"sim\":{\"mode\":\"off\",\"modes\":[\"off\",\"normal\"]}") != std::string::npos);
    CHECK(bench.post("/api/sim", "{\"mode\":\"other\"}").status == 400);
    CHECK(bench.post("/api/sim", "{}").status == 400);
    CHECK(bench.post("/api/sim", "{\"mode\":\"normal\"}").status == 200);
    CHECK(bench.host.mode == "normal");
    CHECK(bench.post("/api/settings", "{\"key\":\"panel_sim\",\"value\":\"0\"}").status == 200);
    CHECK(bench.post("/api/sim", "{\"mode\":\"off\"}").status == 403);
    CHECK(bench.get("/api/readings").body.find("\"sim\"") == std::string::npos);
    CHECK(bench.post("/api/settings", "{\"key\":\"panel_sim\",\"value\":\"1\"}").status == 200);
    bench.host.modes.clear();
    CHECK(bench.post("/api/sim", "{\"mode\":\"off\"}").status == 404);
    Settings fresh;
    CHECK(fresh.panel_sim == "1" && fresh.power_control == "0" && fresh.max_power_w == "0");
    CHECK(fresh.set("max_power_w", "300") && fresh.max_power_w == "300");
    CHECK(!fresh.set("max_power_w", "100001") && !fresh.set("max_power_w", "-1") && !fresh.set("max_power_w", "1.5"));
    CHECK(!fresh.set("max_power_w", "") && !fresh.set("power_control", "yes"));
    return 0;
}

// The look on GitHub is asked only from a signed-in session, with update_github on and while a restart is safe.
static int github() {
    Bench bench;
    bench.host.from_github = true;
    bench.set_password();
    CHECK(bench.post("/api/update/github", "{}").status == 401);
    CHECK(bench.get("/api/update/github").status == 401);
    CHECK(bench.sign_in());
    bench.host.from_github = false;
    CHECK(bench.post("/api/update/github", "{}").body == "{\"error\":\"update_refused\",\"reason\":\"disabled\"}");
    bench.host.from_github = true;
    bench.host.restartable = false;
    CHECK(bench.post("/api/update/github", "{}").status == 409);
    CHECK(bench.host.looks == 0);
    bench.host.restartable = true;
    CHECK(bench.get("/api/update/github").body == "{\"state\":\"idle\"}");
    CHECK(bench.post("/api/update/github", "{}").status == 200);
    CHECK(bench.get("/api/update/github").body == "{\"state\":\"checking\"}");
    CHECK(bench.post("/api/update/github", "{}").status == 409);
    CHECK(bench.host.looks == 1);
    return 0;
}

// Back to the previous image: a session, an update switch, the word of the person and a safe moment.
static int go_back() {
    Bench bench;
    bench.set_password();
    const std::string yes = "{\"confirm\":\"yes\"}";
    CHECK(bench.post("/api/update/revert", yes).status == 401);
    CHECK(bench.sign_in());
    CHECK(bench.post("/api/update/revert", yes).body == "{\"error\":\"update_refused\",\"reason\":\"disabled\"}");
    bench.host.direct = true;
    for (const char* body : {"{}", "{\"confirm\":\"no\"}", "["}) {
        CHECK(bench.post("/api/update/revert", body).status == 400);
    }
    bench.host.restartable = false;
    CHECK(bench.post("/api/update/revert", yes).status == 409);
    CHECK(bench.host.reverts == 0);
    bench.host.restartable = true;
    bench.host.back = "busy";
    CHECK(bench.post("/api/update/revert", yes).body == "{\"error\":\"busy\"}");
    bench.host.back = "image_rejected";
    CHECK(bench.post("/api/update/revert", yes).status == 403 && bench.host.restarts == 0);
    bench.host.direct = false;
    bench.host.from_github = true;
    bench.host.back = "ok";
    CHECK(bench.post("/api/update/revert", yes).status == 200 && bench.host.restarts == 1);
    return 0;
}

// The status says whether the node is joined to the server and how often it lost it.
static int broker_in_the_status() {
    Bench bench;
    bench.set_password();
    CHECK(bench.sign_in());
    CHECK(bench.get("/api/status").body.find("\"broker\":{\"state\":\"off\",\"drops\":0}}") != std::string::npos);
    bench.host.link = {"waiting", 3};
    CHECK(bench.get("/api/status").body.find("\"broker\":{\"state\":\"waiting\",\"drops\":3}}") != std::string::npos);
    return 0;
}

// The functions of a node are seen and switched only from a signed-in session.
static int functions() {
    Bench bench;
    bench.host.functions = {{"uecp", "switch", "0", {}}};
    bench.set_password();
    CHECK(bench.get("/api/controls").status == 401);
    CHECK(bench.post("/api/control", "{\"name\":\"uecp\",\"value\":\"1\"}").status == 401);
    CHECK(bench.host.functions[0].value == "0");
    CHECK(bench.sign_in());
    CHECK(bench.get("/api/controls").body ==
          "{\"controls\":[{\"name\":\"uecp\",\"kind\":\"switch\",\"value\":\"0\",\"choices\":[]}]}");
    CHECK(bench.post("/api/control", "{\"name\":\"uecp\",\"value\":\"1\"}").status == 200);
    CHECK(bench.host.functions[0].value == "1");
    const PanelResponse refused = bench.post("/api/control", "{\"name\":\"uecp\",\"value\":\"yes\"}");
    CHECK(refused.status == 400 && refused.body == "{\"error\":\"not_accepted\",\"reason\":\"not_a_switch\"}");
    CHECK(bench.post("/api/control", "{\"name\":\"uecp\"}").status == 400);
    CHECK(bench.post("/api/control", "[").status == 400);
    // A warning goes on air only with the word of the person; taking it off needs none.
    bench.host.functions.push_back({"ews_alarm", "choice", "off", {"off", "test", "alarm"}});
    const PanelResponse unconfirmed = bench.post("/api/control", "{\"name\":\"ews_alarm\",\"value\":\"alarm\"}");
    CHECK(unconfirmed.status == 400 && unconfirmed.body.find("confirmation_needed") != std::string::npos);
    CHECK(bench.host.functions[1].value == "off");
    CHECK(bench.post("/api/control", "{\"name\":\"ews_alarm\",\"value\":\"test\",\"confirm\":\"yes\"}").status == 200);
    CHECK(bench.host.functions[1].value == "test");
    CHECK(bench.post("/api/control", "{\"name\":\"ews_alarm\",\"value\":\"off\"}").status == 200);
    return 0;
}

// The power timetable of a node: its text, the local time and the worst case of the kept settings.
static int timetable_settings() {
    Settings fresh;
    CHECK(fresh.power_schedule == "0" && fresh.power_slots.empty() && fresh.power_utc_offset_min == "0");
    CHECK(fresh.set("power_schedule", "1") && !fresh.set("power_schedule", "on"));
    CHECK(fresh.set("power_slots", "23:00=50,07:00=300") && fresh.set("power_slots", ""));
    for (const char* bad : {"7:00=1", "24:00=1", "07:60=1", "07:00=", "07:00=1,", "07:00=1,07:00=2", "07:00=100001",
                            "07:00 1", ",07:00=1"}) {
        CHECK(!fresh.set("power_slots", bad));
    }
    std::vector<PowerSlot> slots;
    CHECK(parse_power_slots("23:00=50,07:00=300", slots) && slots.size() == 2 && slots[0].minute == 420 && slots[0].watts == 300);
    std::string many;
    for (int hour = 0; hour < 13; ++hour) many += (hour ? "," : "") + std::string(hour < 10 ? "0" : "") + std::to_string(hour) + ":00=1";
    CHECK(!parse_power_slots(many, slots) && slots.size() == 2);
    CHECK(fresh.set("power_utc_offset_min", "-60") && fresh.set("power_utc_offset_min", "840"));
    CHECK(!fresh.set("power_utc_offset_min", "841") && !fresh.set("power_utc_offset_min", "-721"));
    CHECK(!fresh.set("power_utc_offset_min", "-") && !fresh.set("power_utc_offset_min", "1h"));
    Settings fallback;
    CHECK(fallback.power_fallback == "link" && fallback.power_fallback_delay_s == "300");
    CHECK(fallback.set("power_fallback", "silent") && !fallback.set("power_fallback", "never"));
    CHECK(fallback.set("power_fallback_delay_s", "60") && fallback.set("power_fallback_delay_s", "86400"));
    CHECK(!fallback.set("power_fallback_delay_s", "59") && !fallback.set("power_fallback_delay_s", "86401"));
    CHECK(!fallback.set("power_fallback_delay_s", "") && !fallback.set("power_fallback_delay_s", "-60"));
    // Every value at its longest is still read back.
    CHECK(fresh.set("mqtt_uri", "mqtts://" + std::string(120, 'a')) && fresh.set("node_id", std::string(32, 'n')));
    CHECK(fresh.set("ntp_server", std::string(64, 'n')) && fresh.set("github_owner", std::string(39, 'o')));
    CHECK(fresh.set("audio_sap_session", std::string(80, 's')));
    CHECK(fresh.set("audio_link_align", "1") && fresh.set("audio_link_align", "0") && fresh.set("audio_link_align", ""));
    CHECK(!fresh.set("audio_link_align", "on"));
    CHECK(fresh.values().count("audio_link_align") == 1);
    CHECK(fresh.set("power_slots", many.substr(0, many.rfind(','))));
    for (const char* key : {"ip_address", "ip_gateway", "ip_dns"}) CHECK(fresh.set(key, "192.168.100.100"));
    CHECK(fresh.set("ip_netmask", "255.255.255.252") && fresh.set("audio_group", "239.100.100.100"));
    CHECK(fresh.set("audio_group_b", "239.100.100.101"));
    Settings read;
    std::uint32_t revision = 0;
    CHECK(decode_config(encode_config(fresh, 999999999), read, revision) && read.power_slots == fresh.power_slots);
    return 0;
}

static int passwords() {
    CHECK(pbkdf2_sha256_hex("password", "salt", 1) == "120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b");
    CHECK(pbkdf2_sha256_hex("password", "salt", 2) == "ae4d0c95af6b46d32d0adff928f06dd02a303f8ef3c251dfd6e2d85a95474c43");
    CHECK(pbkdf2_sha256_hex("password", "salt", 4096) == "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a");
    CHECK(password_refusal("short", "node-1") != nullptr);
    CHECK(password_refusal("aaaaaaaaaaaa", "node-1") != nullptr);
    CHECK(password_refusal("my-Password-99", "node-1") != nullptr);
    CHECK(password_refusal("NEXUSWAVE-2000", "node-1") != nullptr);
    CHECK(password_refusal("xx-node-1-xx", "node-1") != nullptr);
    CHECK(password_refusal(std::string(65, 'a'), "node-1") != nullptr);
    CHECK(password_refusal(kGood, "node-1") == nullptr);
    std::array<std::uint8_t, kSaltBytes> salt{};
    const std::string record = make_password_record(kGood, salt, 3);
    CHECK(record.find(kGood) == std::string::npos);
    CHECK(check_password(kGood, record));
    CHECK(!check_password("correct horse 43", record));
    for (const char* bad : {"", "1$3$00$00", "2$3$aa$bb", "1$0$00000000000000000000000000000000$00", "1$x$a$b"}) {
        CHECK(!check_password(kGood, bad));
    }
    return 0;
}

static int no_password_from_the_factory() {
    Bench bench;
    CHECK(bench.config.settings().web_panel == "0");
    CHECK(bench.get("/api/session").body == "{\"password_set\":false,\"signed_in\":false}");
    for (const char* path : {"/api/status", "/api/settings", "/api/pins"}) CHECK(bench.get(path).status == 403);
    for (const char* path : {"/api/login", "/api/settings", "/api/restart", "/api/password"}) {
        CHECK(bench.post(path, "{\"password\":\"\",\"key\":\"web_panel\",\"value\":\"1\"}").status == 403);
    }
    CHECK(bench.host.restarts == 0);
    std::string answer;
    CHECK(bench.console.handle("panel password admin", answer));
    CHECK(answer.rfind("not accepted", 0) == 0 && bench.store.record.empty());
    CHECK(!bench.console.handle("panels", answer));
    return 0;
}

static int nothing_without_a_session() {
    Bench bench;
    bench.set_password();
    CHECK(bench.get("/api/status").status == 401);
    CHECK(bench.post("/api/settings", "{\"key\":\"node_id\",\"value\":\"other\"}").status == 401);
    CHECK(bench.post("/api/restart", "{}").status == 401);
    CHECK(bench.config.settings().node_id == "node-1" && bench.host.restarts == 0);
    bench.cookie = "nxs=00000000000000000000000000000000";
    CHECK(bench.get("/api/status").status == 401);
    return 0;
}

static int readings_need_a_session_and_do_not_keep_it() {
    Bench bench;
    bench.set_password();
    CHECK(bench.get("/api/readings").status == 401);
    CHECK(bench.sign_in());
    CHECK(bench.get("/api/readings").body == "{\"available\":false,\"simulated\":false,\"readings\":[]}");
    bench.host.shown = {{{"forward_power_w", "300", "ok"}}, true};
    CHECK(bench.get("/api/readings").body ==
          "{\"available\":true,\"simulated\":true,\"readings\":[{\"name\":\"forward_power_w\",\"value\":\"300\",\"state\":\"ok\"}]}");
    CHECK(bench.get("/api/readings", kSessionIdleMs).status == 200);
    CHECK(bench.get("/api/readings", kSessionIdleMs + 1).status == 401);  // asking for them is not using the panel
    return 0;
}

static int settings_and_restart() {
    Bench bench;
    bench.set_password();
    CHECK(bench.sign_in());
    CHECK(bench.cookie.rfind("nxs=", 0) == 0);
    CHECK(bench.get("/api/status").body.find("nothing_on_chip") != std::string::npos);
    CHECK(bench.get("/api/settings").body.find("\"web_panel\":\"0\"") != std::string::npos);
    CHECK(bench.get("/api/pins").status == 200);
    CHECK(bench.post("/api/settings", "{\"key\":\"node_id\",\"value\":\"rds-a\"}").status == 200);
    CHECK(bench.config.settings().node_id == "rds-a");
    CHECK(bench.post("/api/settings", "{\"key\":\"update_direct\",\"value\":\"yes\"}").status == 400);
    CHECK(bench.post("/api/settings", "{\"key\":\"unknown\",\"value\":\"1\"}").status == 400);
    CHECK(bench.post("/api/settings", "not json").status == 400);
    CHECK(bench.panel.handle({"POST", "/api/restart", "text/plain", bench.cookie, "{}"}, 0).status == 415);
    CHECK(bench.panel.handle({"DELETE", "/api/settings", "", bench.cookie, ""}, 0).status == 405);
    CHECK(bench.post("/api/restart", std::string(kMaxPanelBody + 1, ' ')).status == 413);
    CHECK(bench.post("/api/transmitter/start", "{}").status == 404);
    bench.host.restartable = false;
    CHECK(bench.post("/api/restart", "{}").status == 409);
    CHECK(bench.host.restarts == 0);
    bench.host.restartable = true;
    CHECK(bench.post("/api/restart", "{}").status == 200);
    CHECK(bench.host.restarts == 1);
    return 0;
}

static int sessions_end() {
    Bench bench;
    bench.set_password();
    CHECK(bench.sign_in());
    CHECK(bench.get("/api/status", kSessionIdleMs).status == 200);
    CHECK(bench.get("/api/status", 2 * kSessionIdleMs + 1).status == 401);
    CHECK(bench.sign_in());
    const std::string old = bench.cookie;
    CHECK(bench.post("/api/logout", "{}").status == 200);
    bench.cookie = old;
    CHECK(bench.get("/api/status").status == 401);
    CHECK(bench.sign_in());
    std::string answer;
    CHECK(bench.console.handle("panel password another secret 7", answer) && answer == "saved");
    CHECK(bench.get("/api/status").status == 401);  // a new password ends the sessions
    CHECK(bench.console.handle("panel clear", answer));
    CHECK(bench.get("/api/session").body.find("\"password_set\":false") != std::string::npos);
    return 0;
}

static int password_change() {
    Bench bench;
    bench.set_password();
    CHECK(bench.sign_in());
    CHECK(bench.post("/api/password", "{\"current\":\"wrong one here\",\"new\":\"another secret 7\"}").status == 403);
    CHECK(bench.post("/api/password", "{\"current\":\"correct horse 42\",\"new\":\"short\"}").status == 400);
    CHECK(bench.post("/api/password", "{\"current\":\"correct horse 42\",\"new\":\"another secret 7\"}").status == 200);
    CHECK(bench.get("/api/status").status == 200);  // the one who changed it stays
    bench.cookie.clear();
    CHECK(!bench.sign_in());
    CHECK(bench.sign_in("another secret 7"));
    bench.store.fail = true;
    CHECK(bench.post("/api/password", "{\"current\":\"another secret 7\",\"new\":\"a third secret 9\"}").status == 500);
    return 0;
}

static int broker_address_is_for_the_serial_port() {
    Bench bench;
    bench.set_password();
    CHECK(bench.sign_in());
    const PanelResponse refused = bench.post("/api/settings", "{\"key\":\"mqtt_uri\",\"value\":\"mqtts://elsewhere\"}");
    CHECK(refused.status == 403 && refused.body.find("serial_only") != std::string::npos);
    CHECK(bench.config.settings().mqtt_uri.empty());
    CHECK(bench.get("/api/settings").body.find("\"serial_only\":[\"mqtt_uri\"]") != std::string::npos);
    return 0;
}

static int an_image_needs_a_session() {
    Bench bench;
    const char* type = "application/octet-stream";
    const auto ask = [&bench](const char* method, const char* content) {
        return bench.panel.may_upload({method, "/api/update", content, bench.cookie, ""}, 0).status;
    };
    CHECK(ask("POST", type) == 403);  // no password on the node
    bench.set_password();
    CHECK(ask("POST", type) == 401);
    CHECK(bench.sign_in());
    CHECK(ask("GET", type) == 405);
    CHECK(ask("POST", "application/x-www-form-urlencoded") == 415);
    bench.host.restartable = false;
    CHECK(ask("POST", type) == 409);
    bench.host.restartable = true;
    CHECK(ask("POST", type) == 200);
    CHECK(WebPanel::upload_answer(UpdateResult::kOk).status == 200);
    const PanelResponse refused = WebPanel::upload_answer(UpdateResult::kNotNewer);
    CHECK(refused.status == 403 && refused.body == "{\"error\":\"update_refused\",\"reason\":\"not_newer\"}");
    return 0;
}

static int wrong_passwords_wait() {
    Bench bench;
    bench.set_password();
    for (unsigned i = 0; i < kFreeFailures; ++i) CHECK(!bench.sign_in("wrong password", 1000));
    CHECK(bench.post("/api/login", "{\"password\":\"correct horse 42\"}", 1000).status == 429);
    CHECK(bench.sign_in(kGood, 1000 + kFirstLockMs));
    return 0;
}

int main() {
    if (passwords() || no_password_from_the_factory() || nothing_without_a_session() || settings_and_restart() || sessions_end() ||
        readings_need_a_session_and_do_not_keep_it() ||
        password_change() || wrong_passwords_wait() ||
        broker_address_is_for_the_serial_port() || an_image_needs_a_session() || simulation() || functions() || github() || go_back() ||
        broker_in_the_status() ||
        timetable_settings()) {
        return 1;
    }
    std::printf("web panel: ok\n");
    return 0;
}
