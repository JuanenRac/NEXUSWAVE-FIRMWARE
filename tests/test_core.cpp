// NEXUSWAVE-FIRMWARE - tests of the core.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdio>

#include "../firmware_base/core/topic.hpp"
#include "../firmware_base/core/command_guard.hpp"
#include "../firmware_base/core/health.hpp"

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

int main() {
    CHECK(nexuswave::topic("mpx-1", "state.heartbeat") == "nexuswave/mpx-1/state/heartbeat");
    CHECK(nexuswave::topic("a/b", "state.heartbeat").empty());
    nexuswave::CommandGuard guard;
    CHECK(guard.check("r1", 100, 10) == nexuswave::CommandVerdict::kAccept);
    CHECK(guard.check("r1", 100, 20) == nexuswave::CommandVerdict::kRepeated);
    CHECK(guard.check("r2", 100, 100) == nexuswave::CommandVerdict::kExpired);
    CHECK(guard.check("", 100, 10) == nexuswave::CommandVerdict::kInvalid);
    CHECK(nexuswave::worst(nexuswave::Health::kOk, nexuswave::Health::kFault) == nexuswave::Health::kFault);
    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
