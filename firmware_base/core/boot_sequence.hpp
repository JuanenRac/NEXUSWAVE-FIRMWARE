// NEXUSWAVE-FIRMWARE - boot sequence and watchdog as a model.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Pure model: time and the result of each step are passed in; nothing here
// touches a timer, a reset line or any hardware. The values of BootConfig are
// the defaults of firmware_base/boot.config.json.

#pragma once

#include <cstdint>

namespace nexuswave {

constexpr std::uint32_t kDefaultStepTimeoutMs = 10000;
constexpr std::uint32_t kDefaultWatchdogTimeoutMs = 2000;
constexpr std::uint8_t kDefaultMaxBootAttempts = 3;

struct BootConfig {
    std::uint32_t step_timeout_ms = kDefaultStepTimeoutMs;
    std::uint32_t watchdog_timeout_ms = kDefaultWatchdogTimeoutMs;
    std::uint8_t max_boot_attempts = kDefaultMaxBootAttempts;
};

// The order of the phases is the order of the boot. kSafe is reached from any phase and is final.
enum class BootPhase { kReset, kSelfTest, kLoadConfig, kStartLink, kRunning, kSafe };

enum class BootReason { kNone, kStepFailed, kStepTimeout, kTooManyAttempts };

inline const char* boot_phase_name(BootPhase phase) {
    switch (phase) {
        case BootPhase::kReset:
            return "reset";
        case BootPhase::kSelfTest:
            return "self_test";
        case BootPhase::kLoadConfig:
            return "load_config";
        case BootPhase::kStartLink:
            return "start_link";
        case BootPhase::kRunning:
            return "running";
        case BootPhase::kSafe:
            return "safe";
    }
    return "unknown";
}

class BootSequence {
public:
    explicit BootSequence(BootConfig config) : config_(config) {}

    // `attempts` is how many boots in a row did not reach kRunning; the platform keeps that count.
    void start(std::uint64_t now_ms, std::uint8_t attempts) {
        if (phase_ != BootPhase::kReset) return;
        if (attempts >= config_.max_boot_attempts) {
            enter_safe(BootReason::kTooManyAttempts);
            return;
        }
        enter(BootPhase::kSelfTest, now_ms);
    }

    // Reports that `phase` finished. Anything but the current phase is ignored (returns false).
    bool step_done(BootPhase phase, std::uint64_t now_ms) {
        if (!in_progress() || phase != phase_) return false;
        enter(static_cast<BootPhase>(static_cast<int>(phase_) + 1), now_ms);
        return true;
    }

    void step_failed(BootPhase phase) {
        if (in_progress() && phase == phase_) enter_safe(BootReason::kStepFailed);
    }

    // Call regularly; a step that takes longer than step_timeout_ms ends in the safe phase.
    void tick(std::uint64_t now_ms) {
        if (in_progress() && now_ms >= entered_at_ && now_ms - entered_at_ > config_.step_timeout_ms) {
            enter_safe(BootReason::kStepTimeout);
        }
    }

    BootPhase phase() const { return phase_; }
    BootReason reason() const { return reason_; }

    // The count to store for the next boot: reaching kRunning clears it, anything else adds one (saturating).
    static std::uint8_t next_attempts(BootPhase reached, std::uint8_t attempts) {
        if (reached == BootPhase::kRunning) return 0;
        return attempts == 255 ? attempts : static_cast<std::uint8_t>(attempts + 1);
    }

private:
    bool in_progress() const { return phase_ != BootPhase::kReset && phase_ != BootPhase::kRunning && phase_ != BootPhase::kSafe; }
    void enter(BootPhase phase, std::uint64_t now_ms) {
        phase_ = phase;
        entered_at_ = now_ms;
    }
    void enter_safe(BootReason reason) {
        phase_ = BootPhase::kSafe;
        reason_ = reason;
    }

    BootConfig config_;
    BootPhase phase_ = BootPhase::kReset;
    BootReason reason_ = BootReason::kNone;
    std::uint64_t entered_at_ = 0;
};

// Expires when it is not fed for longer than the timeout. Inactive until started.
class Watchdog {
public:
    explicit Watchdog(std::uint32_t timeout_ms) : timeout_ms_(timeout_ms) {}

    void start(std::uint64_t now_ms) {
        active_ = true;
        last_feed_ = now_ms;
    }
    void feed(std::uint64_t now_ms) {
        if (active_) last_feed_ = now_ms;
    }
    bool expired(std::uint64_t now_ms) const { return active_ && now_ms >= last_feed_ && now_ms - last_feed_ > timeout_ms_; }

private:
    std::uint32_t timeout_ms_;
    bool active_ = false;
    std::uint64_t last_feed_ = 0;
};

}  // namespace nexuswave
