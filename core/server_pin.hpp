// =============================================================================
// SYNWAVE - core/server_pin.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// How the screen trusts the server it talks to over HTTPS: the SHA-256 fingerprint of its certificate, read while the
// screen is paired and confirmed by a person. There is no "https without looking": without a fingerprint the screen
// does not connect, and a different certificate fails the handshake. The connection itself is main/net.cpp.
#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>

namespace synwave::hmi::pin {

constexpr std::size_t kDigestBytes = 32;
constexpr std::size_t kHexLength = 2 * kDigestBytes;

// A fingerprint as it is stored: 64 lowercase hexadecimal digits.
inline bool is_valid(std::string_view stored) {
    if (stored.size() != kHexLength) {
        return false;
    }
    for (char c : stored) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
            return false;
        }
    }
    return true;
}

inline std::string to_hex(const std::uint8_t* digest, std::size_t length) {
    static const char kDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(length * 2);
    for (std::size_t i = 0; i < length; ++i) {
        out.push_back(kDigits[digest[i] >> 4]);
        out.push_back(kDigits[digest[i] & 15]);
    }
    return out;
}

// True when the digest of the certificate presented is the stored fingerprint. The comparison takes the same time
// wherever the first difference is.
inline bool matches(const std::uint8_t* digest, std::string_view stored) {
    if (digest == nullptr || !is_valid(stored)) {
        return false;
    }
    const std::string seen = to_hex(digest, kDigestBytes);
    unsigned difference = 0;
    for (std::size_t i = 0; i < kHexLength; ++i) {
        difference |= static_cast<unsigned>(seen[i] ^ stored[i]);
    }
    return difference == 0;
}

// The way browsers and openssl write it, "AB:CD:..", in two lines of 16 bytes, to compare by eye. Anything that is
// not a fingerprint gives nothing.
inline std::string shown(std::string_view stored) {
    std::string out;
    if (!is_valid(stored)) {
        return out;
    }
    for (std::size_t i = 0; i < kHexLength; ++i) {
        if (i != 0 && i % 2 == 0) {
            out.push_back(i == kHexLength / 2 ? '\n' : ':');
        }
        const char c = stored[i];
        out.push_back(c >= 'a' ? static_cast<char>(c - 'a' + 'A') : c);
    }
    return out;
}

// What the verify callback of a handshake reads, since the library gives it no pointer of ours: the fingerprint it
// must meet, whether it only reads the one presented (pairing: a person compares it before it is kept) and the one that
// arrived. A Scope owns it for one request and puts it back to the safe state on every way out, so that the "only read
// it" mode can never be left on for the next request.
struct Context {
    std::mutex mutex;
    std::string want;
    bool capture = false;
    std::string seen;

    class Scope {
    public:
        Scope(Context& context, std::string_view want, bool capture) : context_(context), guard_(context.mutex) {
            context_.want.assign(want);
            context_.capture = capture;
            context_.seen.clear();
        }
        ~Scope() {
            context_.capture = false;
            context_.want.clear();
            context_.seen.clear();
        }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
        // The fingerprint of the certificate of the last handshake of this request, empty when none arrived.
        std::string seen() const { return context_.seen; }

    private:
        Context& context_;
        std::lock_guard<std::mutex> guard_;
    };

    // The decision of the handshake about the certificate of the server itself.
    bool accept(const std::uint8_t* digest) {
        seen = to_hex(digest, kDigestBytes);
        return capture || matches(digest, want);
    }
};

}  // namespace synwave::hmi::pin
