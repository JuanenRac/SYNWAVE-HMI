// =============================================================================
// SYNWAVE - core/tech_code.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The technician code that authorises installing an update from the screen. There is no code from the factory and none
// in this repository: it is set on the screen, and only its salted hash is kept. After too many wrong tries the screen
// waits, and the count outlives a restart. A right code allows one installation, soon after.
//
// The settings partition is not encrypted and a short code can be found from its hash: this stops a person at the
// screen, not one who holds the board and can write its flash.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

#include "ed25519_verify.hpp"

namespace synwave::hmi {

constexpr std::size_t kMinCode = 4;
constexpr std::size_t kMaxCode = 12;
constexpr std::uint64_t kCodeAllowsMs = 2 * 60 * 1000;
constexpr int kCodeRounds = 2000;

// What is saved.
struct CodeRecord {
    bool set = false;
    std::array<std::uint8_t, 16> salt{};
    std::array<std::uint8_t, 64> hash{};
    int failures = 0;
};

// Chosen when the firmware is built.
struct CodeLimits {
    int tries = 5;
    std::uint64_t lock_ms = 15 * 60 * 1000;
};

enum class CodeResult { Ok, Wrong, Locked, NotSet, Invalid };

inline bool valid_code(std::string_view code) {
    if (code.size() < kMinCode || code.size() > kMaxCode) {
        return false;
    }
    for (char c : code) {
        if (c < '0' || c > '9') {
            return false;
        }
    }
    return true;
}

inline std::array<std::uint8_t, 64> code_hash(std::string_view code, const std::array<std::uint8_t, 16>& salt) {
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(code.data());
    std::array<std::uint8_t, 64> out{};
    ed25519::sha512(salt.data(), salt.size(), bytes, code.size(), nullptr, 0, out.data());
    for (int i = 1; i < kCodeRounds; ++i) {
        std::array<std::uint8_t, 64> next{};
        ed25519::sha512(salt.data(), salt.size(), out.data(), out.size(), bytes, code.size(), next.data());
        out = next;
    }
    return out;
}

// Not thread safe: the caller keeps one lock around it, and saves record() when changed() says so.
class CodeGate {
public:
    CodeGate() = default;
    CodeGate(const CodeRecord& record, const CodeLimits& limits, std::uint64_t now_ms) : record_(record), limits_(limits) {
        // there is no clock over a restart: a lock that was running starts again, whole
        if (record_.failures >= limits_.tries) {
            locked_until_ = now_ms + limits_.lock_ms;
        }
    }

    bool is_set() const { return record_.set; }
    const CodeRecord& record() const { return record_; }

    // True once after the record changed.
    bool changed() {
        const bool was = changed_;
        changed_ = false;
        return was;
    }

    CodeResult unlock(std::string_view code, std::uint64_t now_ms) {
        const CodeResult result = verify(code, now_ms);
        if (result == CodeResult::Ok) {
            allowed_until_ = now_ms + kCodeAllowsMs;
        }
        return result;
    }

    // Whether an installation may start now; the permission is used up.
    bool take(std::uint64_t now_ms) {
        const bool allowed = now_ms < allowed_until_;
        allowed_until_ = 0;
        return allowed;
    }

    // Sets the first code, or changes it when `current` is right. `salt` comes from the hardware random generator.
    CodeResult define(std::string_view current, std::string_view next, const std::array<std::uint8_t, 16>& salt,
                      std::uint64_t now_ms) {
        if (!valid_code(next)) {
            return CodeResult::Invalid;
        }
        if (record_.set) {
            const CodeResult result = verify(current, now_ms);
            if (result != CodeResult::Ok) {
                return result;
            }
        }
        record_.set = true;
        record_.salt = salt;
        record_.hash = code_hash(next, salt);
        record_.failures = 0;
        allowed_until_ = 0;
        changed_ = true;
        return CodeResult::Ok;
    }

private:
    CodeResult verify(std::string_view code, std::uint64_t now_ms) {
        if (!record_.set) {
            return CodeResult::NotSet;
        }
        if (record_.failures >= limits_.tries) {
            if (now_ms < locked_until_) {
                return CodeResult::Locked;
            }
            record_.failures = 0;
            changed_ = true;
        }
        std::uint8_t difference = 1;
        if (valid_code(code)) {
            const std::array<std::uint8_t, 64> given = code_hash(code, record_.salt);
            difference = 0;
            for (std::size_t i = 0; i < given.size(); ++i) {
                difference |= static_cast<std::uint8_t>(given[i] ^ record_.hash[i]);
            }
        }
        if (difference == 0) {
            changed_ = changed_ || record_.failures != 0;
            record_.failures = 0;
            return CodeResult::Ok;
        }
        changed_ = true;
        if (++record_.failures >= limits_.tries) {
            locked_until_ = now_ms + limits_.lock_ms;
            return CodeResult::Locked;
        }
        return CodeResult::Wrong;
    }

    CodeRecord record_;
    CodeLimits limits_;
    std::uint64_t locked_until_ = 0;
    std::uint64_t allowed_until_ = 0;
    bool changed_ = false;
};

}  // namespace synwave::hmi
