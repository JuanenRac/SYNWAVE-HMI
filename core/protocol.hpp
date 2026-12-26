// =============================================================================
// SYNWAVE - core/protocol.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Frames of the USB link between the display and the compute module (draft, docs/USB_PROTOCOL.md). Both ends use this file.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace synwave::hmi {

constexpr std::uint8_t kProtocolVersion = 1;
constexpr std::size_t kHeaderBytes = 8;  // version, type, sequence (2), command id (4)
constexpr std::size_t kCrcBytes = 4;
constexpr std::size_t kMaxPayload = 4096;
constexpr std::size_t kMaxRaw = kHeaderBytes + kMaxPayload + kCrcBytes;
constexpr std::size_t kMaxEncoded = kMaxRaw + kMaxRaw / 254 + 1;  // COBS overhead, without the 00 delimiter

enum class MessageType : std::uint8_t {
    Hello = 1,
    HelloAck = 2,
    Ping = 3,
    Pong = 4,
    State = 5,
    Command = 6,
    CommandResult = 7,
    View = 8,
    PageRequest = 9,
    Page = 10,
    Config = 11,    // module to display: its settings; the display answers with the same type
    LedState = 12,  // display to module: what the front LEDs are doing
    // the pages over the cable (core/usb_api.hpp)
    ApiRequest = 32,
    ApiResponse = 33,
    Subscribe = 34,
    Live = 35,
    PhoneAsk = 36,  // paired phones (docs/PHONE_LINK.md of SYNWAVE-CORE, core/phone_link.hpp)
    PhoneState = 37,
    PhoneOpen = 38,
    PhoneData = 39,
    PhoneClose = 40,
    AudioListen = 45,  // listening to one point of the audio path (core/audio_link.hpp)
    AudioData = 46,
    AudioEnd = 47,
};

struct Frame {
    std::uint8_t version = kProtocolVersion;
    MessageType type = MessageType::Ping;  // an unknown number is kept as is; the receiver ignores it
    std::uint16_t sequence = 0;            // one counter for each direction
    std::uint32_t command_id = 0;          // 0 when the message is not a command
    std::string payload;                   // JSON object, or empty
};

// CRC-32C (Castagnoli), reflected 0x82F63B78, initial value and final XOR 0xFFFFFFFF.
inline std::uint32_t crc32c(std::string_view data) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (char c : data) {
        crc ^= static_cast<std::uint8_t>(c);
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1u) != 0 ? 0x82F63B78u : 0u);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

// Consistent Overhead Byte Stuffing: the output has no 00 byte.
inline std::string cobs_encode(std::string_view data) {
    std::string out(1, '\0');
    std::size_t code_at = 0;
    std::uint8_t code = 1;
    for (std::size_t i = 0; i < data.size(); ++i) {
        if (data[i] != '\0') {
            out.push_back(data[i]);
            ++code;
        }
        if (data[i] == '\0' || code == 0xFF) {
            out[code_at] = static_cast<char>(code);
            code = 1;
            code_at = out.size();
            // A full block at the very end needs no new block.
            if (data[i] != '\0' && i + 1 == data.size()) {
                return out;
            }
            out.push_back('\0');
        }
    }
    out[code_at] = static_cast<char>(code);
    return out;
}

// nullopt when the input is not a valid encoding.
inline std::optional<std::string> cobs_decode(std::string_view data) {
    std::string out;
    std::size_t i = 0;
    while (i < data.size()) {
        const std::size_t code = static_cast<std::uint8_t>(data[i]);
        if (code == 0 || i + code > data.size()) {
            return std::nullopt;
        }
        for (std::size_t j = 1; j < code; ++j) {
            if (data[i + j] == '\0') {
                return std::nullopt;
            }
            out.push_back(data[i + j]);
        }
        i += code;
        if (code != 0xFF && i < data.size()) {
            out.push_back('\0');
        }
    }
    return out;
}

namespace detail {

inline void put_le(std::string& out, std::uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) {
        out.push_back(static_cast<char>((value >> (8 * i)) & 0xFFu));
    }
}

inline std::uint32_t get_le(std::string_view data, std::size_t at, int bytes) {
    std::uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) {
        value |= static_cast<std::uint32_t>(static_cast<std::uint8_t>(data[at + static_cast<std::size_t>(i)])) << (8 * i);
    }
    return value;
}

}  // namespace detail

// Bytes ready for the wire, with the closing 00. Empty when the payload is too long.
inline std::string encode_frame(const Frame& frame) {
    if (frame.payload.size() > kMaxPayload) {
        return {};
    }
    std::string raw;
    raw.reserve(kHeaderBytes + frame.payload.size() + kCrcBytes);
    raw.push_back(static_cast<char>(frame.version));
    raw.push_back(static_cast<char>(frame.type));
    detail::put_le(raw, frame.sequence, 2);
    detail::put_le(raw, frame.command_id, 4);
    raw += frame.payload;
    detail::put_le(raw, crc32c(raw), 4);
    std::string out = cobs_encode(raw);
    out.push_back('\0');
    return out;
}

// Rebuilds frames from a byte stream. Cut frames, noise and loose text (boot messages) are counted and dropped.
class FrameReader {
public:
    std::vector<Frame> feed(std::string_view bytes) {
        std::vector<Frame> frames;
        for (char c : bytes) {
            if (c != '\0') {
                if (buffer_.size() < kMaxEncoded) {
                    buffer_.push_back(c);
                } else {
                    overflow_ = true;
                }
                continue;
            }
            if (!buffer_.empty()) {
                if (auto frame = overflow_ ? std::nullopt : decode(buffer_)) {
                    frames.push_back(std::move(*frame));
                } else {
                    ++dropped_;
                }
            }
            buffer_.clear();
            overflow_ = false;
        }
        return frames;
    }
    void reset() {
        buffer_.clear();
        overflow_ = false;
    }
    std::uint32_t dropped() const { return dropped_; }

private:
    static std::optional<Frame> decode(const std::string& encoded) {
        const std::optional<std::string> raw = cobs_decode(encoded);
        if (!raw || raw->size() < kHeaderBytes + kCrcBytes || raw->size() > kMaxRaw) {
            return std::nullopt;
        }
        const std::size_t body = raw->size() - kCrcBytes;
        if (crc32c(std::string_view(*raw).substr(0, body)) != detail::get_le(*raw, body, 4)) {
            return std::nullopt;
        }
        Frame frame;
        frame.version = static_cast<std::uint8_t>((*raw)[0]);
        frame.type = static_cast<MessageType>(static_cast<std::uint8_t>((*raw)[1]));
        frame.sequence = static_cast<std::uint16_t>(detail::get_le(*raw, 2, 2));
        frame.command_id = detail::get_le(*raw, 4, 4);
        frame.payload = raw->substr(kHeaderBytes, body - kHeaderBytes);
        return frame;
    }

    std::string buffer_;
    std::uint32_t dropped_ = 0;
    bool overflow_ = false;
};

}  // namespace synwave::hmi
