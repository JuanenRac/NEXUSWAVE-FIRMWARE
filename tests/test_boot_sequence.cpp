// NEXUSWAVE-FIRMWARE - tests of the boot sequence and watchdog model.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdio>
#include <cstring>

#include "../firmware_base/core/boot_sequence.hpp"

using nexuswave::BootConfig;
using nexuswave::BootPhase;
using nexuswave::BootReason;
using nexuswave::BootSequence;
using nexuswave::Watchdog;

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

int main() {
    BootConfig config;
    config.step_timeout_ms = 100;
    config.max_boot_attempts = 3;

    {  // a clean boot walks every phase in order
        BootSequence boot(config);
        CHECK(boot.phase() == BootPhase::kReset);
        boot.start(0, 0);
        CHECK(boot.phase() == BootPhase::kSelfTest);
        CHECK(boot.step_done(BootPhase::kSelfTest, 10));
        CHECK(boot.phase() == BootPhase::kLoadConfig);
        CHECK(boot.step_done(BootPhase::kLoadConfig, 20));
        CHECK(boot.phase() == BootPhase::kStartLink);
        CHECK(boot.step_done(BootPhase::kStartLink, 30));
        CHECK(boot.phase() == BootPhase::kRunning);
        CHECK(boot.reason() == BootReason::kNone);
        CHECK(!boot.step_done(BootPhase::kRunning, 40));
        boot.tick(100000);  // running does not time out
        CHECK(boot.phase() == BootPhase::kRunning);
    }
    {  // a step reported out of order is ignored
        BootSequence boot(config);
        boot.start(0, 0);
        CHECK(!boot.step_done(BootPhase::kStartLink, 10));
        CHECK(boot.phase() == BootPhase::kSelfTest);
        boot.step_failed(BootPhase::kLoadConfig);
        CHECK(boot.phase() == BootPhase::kSelfTest);
    }
    {  // a failed step ends in the safe phase for good
        BootSequence boot(config);
        boot.start(0, 0);
        boot.step_failed(BootPhase::kSelfTest);
        CHECK(boot.phase() == BootPhase::kSafe);
        CHECK(boot.reason() == BootReason::kStepFailed);
        CHECK(!boot.step_done(BootPhase::kSelfTest, 10));
        CHECK(boot.phase() == BootPhase::kSafe);
    }
    {  // timeout boundary: exactly the limit is still fine
        BootSequence boot(config);
        boot.start(1000, 0);
        boot.tick(1100);
        CHECK(boot.phase() == BootPhase::kSelfTest);
        boot.tick(1101);
        CHECK(boot.phase() == BootPhase::kSafe);
        CHECK(boot.reason() == BootReason::kStepTimeout);
    }
    {  // each step has its own timer
        BootSequence boot(config);
        boot.start(0, 0);
        boot.step_done(BootPhase::kSelfTest, 90);
        boot.tick(180);
        CHECK(boot.phase() == BootPhase::kLoadConfig);
        boot.tick(191);
        CHECK(boot.phase() == BootPhase::kSafe);
    }
    {  // too many failed boots in a row: straight to safe, without trying again
        BootSequence boot(config);
        boot.start(0, 3);
        CHECK(boot.phase() == BootPhase::kSafe);
        CHECK(boot.reason() == BootReason::kTooManyAttempts);
        BootSequence last(config);
        last.start(0, 2);
        CHECK(last.phase() == BootPhase::kSelfTest);
    }
    {  // the attempt counter
        CHECK(BootSequence::next_attempts(BootPhase::kRunning, 2) == 0);
        CHECK(BootSequence::next_attempts(BootPhase::kLoadConfig, 0) == 1);
        CHECK(BootSequence::next_attempts(BootPhase::kSafe, 254) == 255);
        CHECK(BootSequence::next_attempts(BootPhase::kSafe, 255) == 255);
    }
    {  // watchdog: inactive until started, strict limit, feeding restarts it
        Watchdog dog(2000);
        CHECK(!dog.expired(1000000));
        dog.feed(5);
        CHECK(!dog.expired(1000000));
        dog.start(1000);
        CHECK(!dog.expired(3000));
        CHECK(dog.expired(3001));
        dog.feed(3001);
        CHECK(!dog.expired(5001));
        CHECK(dog.expired(5002));
        CHECK(!dog.expired(10));  // a clock that went backwards is not an expiry
    }
    {  // defaults match the documented configuration
        BootConfig defaults;
        CHECK(defaults.step_timeout_ms == 10000);
        CHECK(defaults.watchdog_timeout_ms == 2000);
        CHECK(defaults.max_boot_attempts == 3);
        CHECK(std::strcmp(nexuswave::boot_phase_name(BootPhase::kSafe), "safe") == 0);
    }

    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
