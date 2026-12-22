// =============================================================================
// SYNWAVE - core/update_trust.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What a program update of the screen must pass. The signature is the one of the SYNWAVE packages (tools of
// SYNWAVE-SERVER): Ed25519, 128 hexadecimal digits, over "synwave-pkg/1|<component>|<version>|<sha256>"; the component
// of the screen is "hmi". Without a good signature, a newer version and the right project inside the image, nothing is
// ever set to start.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "ed25519_verify.hpp"
#include "json.hpp"

namespace synwave::hmi {

// The public key of the SYNWAVE update signatures (only the public half is ever in a repository).
inline constexpr std::array<std::uint8_t, 32> kUpdateKey{
    0x9f, 0x82, 0xf1, 0x17, 0xa9, 0x5f, 0x16, 0x1e, 0x0a, 0xed, 0x38, 0x01, 0x25, 0x0b, 0x51, 0x0f,
    0x03, 0x8c, 0xa5, 0x24, 0xf4, 0x3d, 0x83, 0x62, 0x4f, 0xc1, 0x27, 0x30, 0x50, 0xc5, 0x4b, 0xf0};

inline constexpr std::string_view kProjectName = "synwave_hmi";
inline constexpr std::string_view kRepository = "JuanenRac/SYNWAVE-HMI";
inline constexpr std::size_t kMaxImage = 0x600000;  // one application partition

// Exactly `size` bytes from 2*size hexadecimal digits.
inline bool from_hex(std::string_view text, std::uint8_t* out, std::size_t size) {
    if (text.size() != size * 2) {
        return false;
    }
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        int v = -1;
        if (c >= '0' && c <= '9') {
            v = c - '0';
        } else if (c >= 'a' && c <= 'f') {
            v = c - 'a' + 10;
        } else if (c >= 'A' && c <= 'F') {
            v = c - 'A' + 10;
        }
        if (v < 0) {
            return false;
        }
        out[i / 2] = static_cast<std::uint8_t>(i % 2 == 0 ? v << 4 : out[i / 2] | v);
    }
    return true;
}

inline std::string to_hex(const std::uint8_t* data, std::size_t size) {
    static const char* const digits = "0123456789abcdef";
    std::string out;
    out.reserve(size * 2);
    for (std::size_t i = 0; i < size; ++i) {
        out.push_back(digits[data[i] >> 4]);
        out.push_back(digits[data[i] & 15]);
    }
    return out;
}

// Three or four numbers separated by dots; a missing fourth counts as zero.
inline std::optional<std::array<std::uint32_t, 4>> parse_version(std::string_view text) {
    std::array<std::uint32_t, 4> parts{};
    std::size_t count = 0;
    std::size_t digits = 0;
    for (std::size_t i = 0; i <= text.size(); ++i) {
        const char c = i < text.size() ? text[i] : '.';
        if (c >= '0' && c <= '9') {
            if (count >= 4 || ++digits > 6) {
                return std::nullopt;
            }
            parts[count] = parts[count] * 10 + static_cast<std::uint32_t>(c - '0');
        } else if (c == '.' && digits > 0) {
            ++count;
            digits = 0;
        } else {
            return std::nullopt;
        }
    }
    if (count < 3 || count > 4) {
        return std::nullopt;
    }
    return parts;
}

inline bool newer(std::string_view candidate, std::string_view running) {
    const auto a = parse_version(candidate);
    const auto b = parse_version(running);
    return a && b && *a > *b;
}

inline std::string image_name(std::string_view version) {
    return "synwave-hmi-" + std::string(version) + "-esp32p4-app.bin";
}

// The version a file name carries, or nothing when it is not the application image of the screen.
inline std::optional<std::string> version_of_name(std::string_view name) {
    constexpr std::string_view head = "synwave-hmi-";
    constexpr std::string_view tail = "-esp32p4-app.bin";
    if (name.size() <= head.size() + tail.size() || name.substr(0, head.size()) != head ||
        name.substr(name.size() - tail.size()) != tail) {
        return std::nullopt;
    }
    const std::string_view version = name.substr(head.size(), name.size() - head.size() - tail.size());
    if (!parse_version(version)) {
        return std::nullopt;
    }
    return std::string(version);
}

inline std::string signed_message(std::string_view version, std::string_view sha256_hex) {
    return "synwave-pkg/1|hmi|" + std::string(version) + "|" + std::string(sha256_hex);
}

inline bool signature_good(std::string_view version, std::string_view sha256_hex, std::string_view signature_hex,
                           const std::array<std::uint8_t, 32>& key = kUpdateKey) {
    std::uint8_t signature[64];
    if (!from_hex(signature_hex, signature, sizeof signature)) {
        return false;
    }
    const std::string message = signed_message(version, sha256_hex);
    return ed25519::verify(signature, reinterpret_cast<const std::uint8_t*>(message.data()), message.size(), key.data());
}

// "" when the written image may be set to start, otherwise why not.
inline std::string refusal(std::string_view project, std::string_view image_version, std::string_view stated_version,
                           std::string_view running_version, std::string_view sha256_hex, std::string_view signature_hex,
                           const std::array<std::uint8_t, 32>& key = kUpdateKey) {
    if (project != kProjectName) {
        return "wrong_content";
    }
    if (image_version != stated_version) {
        return "wrong_version";
    }
    if (!newer(stated_version, running_version)) {
        return "not_newer";
    }
    if (!signature_good(stated_version, sha256_hex, signature_hex, key)) {
        return "bad_signature";
    }
    return "";
}

// The first word of a .sha256 or .sig file.
inline std::string first_word(std::string_view text) {
    std::size_t start = 0;
    while (start < text.size() && (text[start] == ' ' || text[start] == '\n' || text[start] == '\r' || text[start] == '\t')) {
        ++start;
    }
    std::size_t end = start;
    while (end < text.size() && text[end] != ' ' && text[end] != '\n' && text[end] != '\r' && text[end] != '\t') {
        ++end;
    }
    return std::string(text.substr(start, end - start));
}

struct Release {
    std::string version;
    std::string image_url;
    std::string sha_url;
    std::string signature_url;
};

// The answer of GET /repos/<repository>/releases/latest. Only addresses of this repository's releases are taken.
// `why` says why there is nothing: no_release or incomplete_release.
inline std::optional<Release> parse_release(std::string_view body, std::string& why) {
    why = "no_release";
    const auto doc = json::parse(body);
    if (!doc) {
        return std::nullopt;
    }
    std::string_view tag = doc->string_at("tag_name");
    if (!tag.empty() && tag.front() == 'v') {
        tag.remove_prefix(1);
    }
    const json::Value* assets = doc->find("assets");
    if (!parse_version(tag) || assets == nullptr || assets->kind != json::Value::Kind::Array) {
        return std::nullopt;
    }
    Release release;
    release.version = std::string(tag);
    const std::string name = image_name(tag);
    const std::string prefix = "https://github.com/" + std::string(kRepository) + "/releases/download/";
    for (const json::Value& asset : assets->items) {
        const std::string_view url = asset.string_at("browser_download_url");
        if (url.substr(0, prefix.size()) != prefix) {
            continue;
        }
        const std::string_view found = asset.string_at("name");
        if (found == name) {
            release.image_url = url;
        } else if (found == name + ".sha256") {
            release.sha_url = url;
        } else if (found == name + ".sig") {
            release.signature_url = url;
        }
    }
    if (release.image_url.empty() || release.sha_url.empty() || release.signature_url.empty()) {
        why = "incomplete_release";
        return std::nullopt;
    }
    why.clear();
    return release;
}

// Where a download may be redirected to: https and a host of GitHub, nothing else.
inline bool redirect_allowed(std::string_view url) {
    constexpr std::string_view scheme = "https://";
    if (url.substr(0, scheme.size()) != scheme) {
        return false;
    }
    std::string_view host = url.substr(scheme.size());
    host = host.substr(0, host.find_first_of("/?#"));
    return host == "github.com" || host == "objects.githubusercontent.com" || host == "release-assets.githubusercontent.com";
}

}  // namespace synwave::hmi
