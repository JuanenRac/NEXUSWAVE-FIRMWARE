// NEXUSWAVE-FIRMWARE - limit and failure tests of the command guard, the topics and the health states.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdint>
#include <cstdio>
#include <string>

#include "../firmware_base/core/command_guard.hpp"
#include "../firmware_base/core/console.hpp"
#include "../firmware_base/core/health.hpp"
#include "../firmware_base/core/topic.hpp"

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

using nexuswave::CommandGuard;
using nexuswave::CommandVerdict;
using nexuswave::Health;

int main() {
    // Expiry boundary: one millisecond before is accepted, the deadline itself is expired.
    {
        CommandGuard guard;
        CHECK(guard.check("a", 100, 99) == CommandVerdict::kAccept);
        CHECK(guard.check("b", 100, 100) == CommandVerdict::kExpired);
        CHECK(guard.check("c", 100, 101) == CommandVerdict::kExpired);
        CHECK(guard.check("d", 0, 0) == CommandVerdict::kExpired);
    }
    // An invalid id wins over an expired time and is never remembered.
    {
        CommandGuard guard;
        CHECK(guard.check("", 0, 100) == CommandVerdict::kInvalid);
        CHECK(guard.check("", 100, 10) == CommandVerdict::kInvalid);
        CHECK(guard.check("", 100, 10) == CommandVerdict::kInvalid);
    }
    // An expired command is not remembered: the same id can be accepted later with a new deadline.
    {
        CommandGuard guard;
        CHECK(guard.check("x", 50, 60) == CommandVerdict::kExpired);
        CHECK(guard.check("x", 200, 60) == CommandVerdict::kAccept);
        CHECK(guard.check("x", 200, 61) == CommandVerdict::kRepeated);
    }
    // A repeated id is refused again and again; ids are case sensitive.
    {
        CommandGuard guard;
        CHECK(guard.check("Req", 100, 1) == CommandVerdict::kAccept);
        CHECK(guard.check("req", 100, 1) == CommandVerdict::kAccept);
        CHECK(guard.check("Req", 100, 2) == CommandVerdict::kRepeated);
        CHECK(guard.check("Req", 100, 3) == CommandVerdict::kRepeated);
    }
    // A repeat that arrives after the deadline reports expiry first.
    {
        CommandGuard guard;
        CHECK(guard.check("r", 100, 10) == CommandVerdict::kAccept);
        CHECK(guard.check("r", 100, 100) == CommandVerdict::kExpired);
    }
    // The memory holds the last 32 ids: the 33rd forgets the oldest one.
    {
        CommandGuard guard;
        for (int index = 0; index < 32; ++index) {
            CHECK(guard.check("id" + std::to_string(index), 1000, 1) == CommandVerdict::kAccept);
        }
        CHECK(guard.check("id0", 1000, 2) == CommandVerdict::kRepeated);
        CHECK(guard.check("id31", 1000, 2) == CommandVerdict::kRepeated);
        CHECK(guard.check("id32", 1000, 3) == CommandVerdict::kAccept);
        // id0 was overwritten by id32 and is accepted again; that evicts id1.
        CHECK(guard.check("id0", 1000, 4) == CommandVerdict::kAccept);
        CHECK(guard.check("id1", 1000, 5) == CommandVerdict::kAccept);
        CHECK(guard.check("id31", 1000, 6) == CommandVerdict::kRepeated);
    }
    // A very long id and the largest times are handled.
    {
        CommandGuard guard;
        const std::string long_id(4096, 'z');
        CHECK(guard.check(long_id, UINT64_MAX, UINT64_MAX - 1) == CommandVerdict::kAccept);
        CHECK(guard.check(long_id, UINT64_MAX, UINT64_MAX - 1) == CommandVerdict::kRepeated);
        CHECK(guard.check("m", UINT64_MAX, UINT64_MAX) == CommandVerdict::kExpired);
    }

    // Topics: forbidden characters in the node id give an empty topic.
    CHECK(nexuswave::topic("", "state.heartbeat").empty());
    CHECK(nexuswave::topic("a/b", "x").empty());
    CHECK(nexuswave::topic("a+b", "x").empty());
    CHECK(nexuswave::topic("a#", "x").empty());
    CHECK(nexuswave::topic("#", "x").empty());
    // A wildcard in the channel would turn a published topic into a filter: refused.
    CHECK(nexuswave::topic("n1", "a.+").empty());
    CHECK(nexuswave::topic("n1", "#").empty());
    CHECK(nexuswave::topic("n1", "a#b").empty());
    // Control characters (line break, carriage return, NUL, tab, DEL) are refused in both parts.
    CHECK(nexuswave::topic("n1\n", "x").empty());
    CHECK(nexuswave::topic("n1", "state\n").empty());
    CHECK(nexuswave::topic("n1", "state\r\n").empty());
    CHECK(nexuswave::topic("n1", std::string("a\0b", 3)).empty());
    CHECK(nexuswave::topic(std::string("n\0", 2), "x").empty());
    CHECK(nexuswave::topic("n\t1", "x").empty());
    CHECK(nexuswave::topic("n1", "a\x7f").empty());
    // Channel dots become slashes; other characters are kept; an empty channel ends in a slash.
    CHECK(nexuswave::topic("n1", "a.b.c") == "nexuswave/n1/a/b/c");
    CHECK(nexuswave::topic("n1", "") == "nexuswave/n1/");
    CHECK(nexuswave::topic("n1", ".") == "nexuswave/n1//");
    CHECK(nexuswave::topic("n-1_x", "state") == "nexuswave/n-1_x/state");

    // A trailing line break makes a different id; a lone line break is a valid id; the ids are not trimmed.
    {
        CommandGuard guard;
        CHECK(guard.check("req", 100, 1) == CommandVerdict::kAccept);
        CHECK(guard.check("req\n", 100, 1) == CommandVerdict::kAccept);
        CHECK(guard.check("req\r\n", 100, 1) == CommandVerdict::kAccept);
        CHECK(guard.check("req\n", 100, 2) == CommandVerdict::kRepeated);
        CHECK(guard.check("\n", 100, 1) == CommandVerdict::kAccept);
        CHECK(guard.check(" ", 100, 1) == CommandVerdict::kAccept);
        CHECK(guard.check(" ", 100, 2) == CommandVerdict::kRepeated);
    }
    // An id with an embedded NUL is kept whole: it does not collide with its prefix.
    {
        CommandGuard guard;
        const std::string with_nul("ab\0cd", 5);
        CHECK(guard.check("ab", 100, 1) == CommandVerdict::kAccept);
        CHECK(guard.check(with_nul, 100, 1) == CommandVerdict::kAccept);
        CHECK(guard.check(with_nul, 100, 2) == CommandVerdict::kRepeated);
    }
    // The memory keeps working over several full turns of the 32 slots.
    {
        CommandGuard guard;
        for (int index = 0; index < 100; ++index) {
            CHECK(guard.check("t" + std::to_string(index), 1000, 1) == CommandVerdict::kAccept);
        }
        CHECK(guard.check("t99", 1000, 2) == CommandVerdict::kRepeated);
        CHECK(guard.check("t68", 1000, 2) == CommandVerdict::kRepeated);
        CHECK(guard.check("t67", 1000, 2) == CommandVerdict::kAccept);
    }
    // The last millisecond before the largest deadline is still valid.
    {
        CommandGuard guard;
        CHECK(guard.check("e", UINT64_MAX, UINT64_MAX - 1) == CommandVerdict::kAccept);
        CHECK(guard.check("f", 1, UINT64_MAX) == CommandVerdict::kExpired);
    }

    // Health: names, worst is symmetric, idempotent and ordered ok < degraded < fault.
    CHECK(std::string(nexuswave::health_name(Health::kOk)) == "ok");
    CHECK(std::string(nexuswave::health_name(Health::kDegraded)) == "degraded");
    CHECK(std::string(nexuswave::health_name(Health::kFault)) == "fault");
    CHECK(std::string(nexuswave::health_name(static_cast<Health>(99))) == "unknown");
    const Health all[] = {Health::kOk, Health::kDegraded, Health::kFault};
    for (const Health a : all) {
        CHECK(nexuswave::worst(a, a) == a);
        CHECK(nexuswave::worst(a, Health::kOk) == a);
        CHECK(nexuswave::worst(a, Health::kFault) == Health::kFault);
        for (const Health b : all) {
            CHECK(nexuswave::worst(a, b) == nexuswave::worst(b, a));
        }
    }
    CHECK(nexuswave::worst(Health::kOk, Health::kDegraded) == Health::kDegraded);

    // The console: a node takes the lines the base does not know, and only those.
    {
        struct Memory : nexuswave::BlobStore {
            bool read(int, std::string&) override { return false; }
            bool write(int, const std::string&) override { return true; }
        } memory;
        struct Actions : nexuswave::ConsoleActions {
            std::string status() override { return "status"; }
            std::string update_github() override { return {}; }
            std::string revert() override { return {}; }
            void reboot() override {}
        } actions;
        nexuswave::ConfigStore config(memory);
        CHECK(nexuswave::run_command("mine", config, actions).rfind("unknown command", 0) == 0);
        std::string seen;
        nexuswave::node_commands() = [&seen](const std::string& line, std::string& answer) {
            seen += line + ";";
            if (line != "mine" && line != "quiet") return false;
            answer = line == "mine" ? "yes" : "";
            return true;
        };
        CHECK(nexuswave::run_command(" mine ", config, actions) == "yes");
        CHECK(nexuswave::run_command("quiet", config, actions).empty());
        CHECK(nexuswave::run_command("status", config, actions) == "status");
        CHECK(nexuswave::run_command("other", config, actions).rfind("unknown command", 0) == 0);
        CHECK(seen == "mine;quiet;other;");
        nexuswave::node_commands() = nullptr;
    }

    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
