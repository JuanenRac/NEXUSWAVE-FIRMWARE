// NEXUSWAVE-FIRMWARE - the update from a GitHub release when a request fails or an answer is not the expected one.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#include "release_source.hpp"
#include "sim_platform.hpp"
#include "update_vectors.hpp"

using namespace nexuswave;

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

namespace {

const RunningImage kRunning{"nexuswave-test", "sim", "0.1.0"};
const std::string kName = "nexuswave-test-0.2.0-sim-app.bin";
const std::string kBase = "https://github.com/JuanenRac/NEXUSWAVE-TEST/releases/download/v0.2.0/";

// The image that kGood signs.
std::string image_bytes() {
    std::string image;
    for (std::size_t i = 0; i < 5000; ++i) image += static_cast<char>((i * 7) % 256);
    return image;
}

struct Github : ReleaseFetcher {
    Release release{"v0.2.0", {{kName, kBase + kName}, {kName + ".sig.json", kBase + kName + ".sig.json"}}};
    std::string signature = kGood;
    std::string image = image_bytes();
    bool fail_latest = false;
    bool fail_text = false;
    bool fail_open = false;
    std::size_t cut_at = std::string::npos;  // the connection is lost after this many bytes of the image
    int opened = 0;

    bool latest(const std::string&, const std::string&, Release& out) override {
        out = release;
        return !fail_latest;
    }
    bool fetch_text(const std::string&, std::size_t limit, std::string& out) override {
        out = signature;
        return !fail_text && out.size() <= limit;
    }
    bool open(const std::string&, Reader& out) override {
        ++opened;
        if (fail_open) return false;
        std::size_t at = 0;
        const std::string data = image;
        const std::size_t cut = cut_at;
        out = [data, cut, at](std::uint8_t* buffer, std::size_t capacity) mutable {
            if (at >= cut) return -1;
            const std::size_t count = std::min({capacity, data.size() - at, cut - at});
            std::memcpy(buffer, data.data() + at, count);
            at += count;
            return static_cast<int>(count);
        };
        return true;
    }
};

// One update on a new node; nothing of a failed one may be left to boot.
UpdateResult update(Github& github) {
    SimSlots slots;
    Updater updater(slots, kRunning, kTestKeyHex);
    UpdatePolicy policy;
    policy.github = true;
    updater.set_policy(policy);
    const UpdateResult result = update_from_github(updater, github, "JuanenRac");
    slots.reboot();
    CHECK(slots.running == (result == UpdateResult::kOk ? 1 : 0));
    return result;
}

void failed_requests() {
    Github good;
    CHECK(update(good) == UpdateResult::kOk);
    Github latest;
    latest.fail_latest = true;
    CHECK(update(latest) == UpdateResult::kNoRelease && latest.opened == 0);
    Github text;
    text.fail_text = true;
    CHECK(update(text) == UpdateResult::kReadFailed && text.opened == 0);
    Github too_long;
    too_long.signature += std::string(kMaxSignatureBytes, ' ');
    CHECK(update(too_long) == UpdateResult::kReadFailed && too_long.opened == 0);
    Github open;
    open.fail_open = true;
    CHECK(update(open) == UpdateResult::kReadFailed);
}

void cuts_and_damage() {
    for (const std::size_t cut : {std::size_t{0}, std::size_t{1}, std::size_t{1024}, std::size_t{4999}}) {
        Github github;
        github.cut_at = cut;
        CHECK(update(github) == UpdateResult::kReadFailed);
    }
    Github shorter;
    shorter.image.resize(4999);
    CHECK(update(shorter) == UpdateResult::kSizeMismatch);
    Github longer;
    longer.image += 'x';
    CHECK(update(longer) == UpdateResult::kSizeMismatch);
    Github changed;
    changed.image[4999] = static_cast<char>(changed.image[4999] ^ 1);
    CHECK(update(changed) == UpdateResult::kHashMismatch);
    Github garbage;
    garbage.signature = "not a signature file";
    CHECK(update(garbage) == UpdateResult::kBadSignatureFile && garbage.opened == 0);
}

void releases_without_the_two_files() {
    for (std::size_t missing = 0; missing < 2; ++missing) {
        Github github;
        github.release.assets.erase(github.release.assets.begin() + static_cast<std::ptrdiff_t>(missing));
        CHECK(update(github) == UpdateResult::kNoRelease && github.opened == 0);
    }
    Github empty;
    empty.release.assets.clear();
    CHECK(update(empty) == UpdateResult::kNoRelease);
    for (const char* tag : {"", "v", "0.2", "v0.2.0-rc1", "vv0.2.0", "v0.2.0 "}) {
        Github github;
        github.release.tag = tag;
        CHECK(update(github) == UpdateResult::kNoRelease);
    }
    ReleaseChoice choice{"kept", "kept", "kept"};
    CHECK(!choose_release(Release{}, "JuanenRac", "nexuswave-test", "sim", choice));
    CHECK(choice.version == "kept" && choice.image_url == "kept");
    // The repository of another component, or of another owner, is not this one.
    Github github;
    CHECK(!choose_release(github.release, "somebody", "nexuswave-test", "sim", choice));
    CHECK(!choose_release(github.release, "JuanenRac", "nexuswave-other", "sim", choice));
}

// An image that failed its self-test, or that a person went back from, is not taken again by the node itself.
void a_version_that_was_left() {
    for (const bool by_hand : {false, true}) {
        SimSlots slots;
        slots.versions[1] = "0.2.0";
        Updater updater(slots, kRunning, kTestKeyHex);
        UpdatePolicy policy;
        policy.github = true;
        updater.set_policy(policy);
        Github github;
        CHECK(update_from_github(updater, github, "JuanenRac", true) == UpdateResult::kOk);
        slots.reboot();
        CHECK(slots.running == 1);
        if (by_hand) {
            CHECK(slots.confirm());
            CHECK(updater.revert() == UpdateResult::kOk);
        }
        slots.reboot();  // without a confirmation the bootloader goes back by itself
        CHECK(slots.running == 0);
        const int opened = github.opened;
        CHECK(update_from_github(updater, github, "JuanenRac", true) == UpdateResult::kRolledBackBefore);
        CHECK(github.opened == opened);
        // A person who asks for it gets it.
        CHECK(update_from_github(updater, github, "JuanenRac") == UpdateResult::kOk);
    }
    CHECK(std::string(update_result_name(UpdateResult::kRolledBackBefore)) == "rolled_back_before");
}

void a_look_that_fails_is_tried_again_sooner() {
    constexpr std::uint32_t kDay = 86400;
    unsigned failures = 0;
    CHECK(github_wait_s(UpdateResult::kNoRelease, failures, kDay) == 900);
    CHECK(github_wait_s(UpdateResult::kReadFailed, failures, kDay) == 1800);
    CHECK(github_wait_s(UpdateResult::kNoRelease, failures, kDay) == 3600);
    for (int i = 0; i < 40; ++i) CHECK(github_wait_s(UpdateResult::kNoRelease, failures, kDay) <= kDay);
    CHECK(github_wait_s(UpdateResult::kNoRelease, failures, kDay) == kDay);
    CHECK(github_wait_s(UpdateResult::kNotNewer, failures, kDay) == kDay && failures == 0);
    CHECK(github_wait_s(UpdateResult::kReadFailed, failures, 600) == 600);
    CHECK(github_wait_s(UpdateResult::kBadSignature, failures, kDay) == kDay);
}

}  // namespace

int main() {
    a_version_that_was_left();
    a_look_that_fails_is_tried_again_sooner();
    failed_requests();
    cuts_and_damage();
    releases_without_the_two_files();
    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
