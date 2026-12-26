// =============================================================================
// SYNWAVE - core/phone_link.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Phones paired with the screen, seen from the screen: it carries bytes between a phone on its Wi-Fi and the computer on
// the USB cable, and shows what the computer says (the pairing window and the paired phones). The encrypted channel ends
// in the computer: no key is kept here. The contract is docs/PHONE_LINK.md of SYNWAVE-CORE. Safe to call from two tasks.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"
#include "protocol.hpp"

namespace synwave::hmi {

constexpr std::uint16_t kPhonePort = 7443;
constexpr std::size_t kPhoneChunk = 2048;       // bytes of a phone stream in one frame
constexpr std::size_t kPhoneQueue = 16;         // frames waiting for the cable before a phone is no longer read
constexpr std::size_t kPhoneBacklog = 3 << 20;  // bytes waiting for a slow phone before it is let go
constexpr std::uint32_t kPhoneWindowS = 120;

inline std::string base64_of(std::string_view data) {
    static const char* const set = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    for (std::size_t i = 0; i < data.size(); i += 3) {
        const std::size_t left = data.size() - i;
        std::uint32_t block = static_cast<std::uint8_t>(data[i]) << 16;
        if (left > 1) block |= static_cast<std::uint32_t>(static_cast<std::uint8_t>(data[i + 1])) << 8;
        if (left > 2) block |= static_cast<std::uint8_t>(data[i + 2]);
        out.push_back(set[(block >> 18) & 63]);
        out.push_back(set[(block >> 12) & 63]);
        out.push_back(left > 1 ? set[(block >> 6) & 63] : '=');
        out.push_back(left > 2 ? set[block & 63] : '=');
    }
    return out;
}

// nullopt when the text is not standard base64.
inline std::optional<std::string> from_base64(std::string_view text) {
    if (text.size() % 4 != 0) {
        return std::nullopt;
    }
    std::string out;
    std::uint32_t block = 0;
    int bits = 0;
    std::size_t padding = 0;
    for (char c : text) {
        int value = -1;
        if (c >= 'A' && c <= 'Z') value = c - 'A';
        else if (c >= 'a' && c <= 'z') value = c - 'a' + 26;
        else if (c >= '0' && c <= '9') value = c - '0' + 52;
        else if (c == '+') value = 62;
        else if (c == '/') value = 63;
        else if (c == '=') {
            ++padding;
            continue;
        }
        if (value < 0 || padding != 0) {
            return std::nullopt;
        }
        block = (block << 6) | static_cast<std::uint32_t>(value);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<char>((block >> bits) & 0xFF));
        }
    }
    if (padding > 2) {
        return std::nullopt;
    }
    return out;
}

struct PairedPhone {
    std::string id;
    std::string name;
    bool connected = false;
    bool operator==(const PairedPhone& o) const { return id == o.id && name == o.name && connected == o.connected; }
};

struct PhoneView {
    bool offered = false;  // the computer offers it
    bool enabled = false;  // switched on at this screen (set by whoever keeps the switch)
    bool control = true;   // off: paired phones read and switch the RF off only
    bool open = false;     // a pairing window
    std::uint32_t left_s = 0;
    std::string url;  // the text of the QR; empty without a window or an address
    std::vector<PairedPhone> phones;
    std::string note;  // "full", "not_saved" or empty
};

// What the screen sends to the computer next.
struct PhoneFrame {
    MessageType type;
    std::uint32_t connection;
    std::string payload;
};

class PhoneRelay {
public:
    // ---- from the computer ----------------------------------------------------------------------------------------

    // The greeting of the computer: a new session. Every connection ends.
    void greeted(std::string_view payload) {
        const std::optional<json::Value> doc = json::parse(payload);
        const json::Value* phone = doc ? doc->find("phone") : nullptr;
        const std::lock_guard<std::mutex> lock(lock_);
        clear();
        offered_ = phone != nullptr && phone->kind == json::Value::Kind::Number && phone->number == 1;
        if (offered_) {
            queue(MessageType::PhoneAsk, 0, "{\"ask\":\"state\"}");
        }
    }

    void frame(const Frame& frame, std::uint64_t now_ms) {
        if (frame.type == MessageType::HelloAck) {
            greeted(frame.payload);
            return;
        }
        const std::optional<json::Value> doc = json::parse(frame.payload);
        const std::lock_guard<std::mutex> lock(lock_);
        if (frame.type == MessageType::PhoneClose) {
            const auto found = connections_.find(frame.command_id);
            if (found != connections_.end()) {
                found->second.closing = true;
            }
        } else if (frame.type == MessageType::PhoneData && doc) {
            const auto found = connections_.find(frame.command_id);
            const std::optional<std::string> bytes = from_base64(doc->string_at("d"));
            if (found == connections_.end() || found->second.closing || !bytes) {
                return;
            }
            found->second.towards += *bytes;
            if (found->second.towards.size() > kPhoneBacklog) {
                found->second.towards.clear();
                found->second.closing = true;
            }
        } else if (frame.type == MessageType::PhoneState && doc) {
            read_state(*doc, now_ms);
        }
    }

    // The cable was lost: nothing of what was known holds.
    void lost() {
        const std::lock_guard<std::mutex> lock(lock_);
        if (offered_ || !connections_.empty()) {
            clear();
        }
    }

    // ---- the screen's own orders ----------------------------------------------------------------------------------

    void open_window(std::uint32_t seconds = kPhoneWindowS) { ask("{\"ask\":\"open\",\"seconds\":" + std::to_string(seconds) + "}"); }
    void close_window() { ask("{\"ask\":\"close\"}"); }
    // "all": every phone.
    void revoke(std::string_view id) { ask("{\"ask\":\"revoke\",\"id\":" + json::quote(id) + "}"); }

    // ---- the phones of the Wi-Fi ----------------------------------------------------------------------------------

    bool offered() const {
        const std::lock_guard<std::mutex> lock(lock_);
        return offered_;
    }
    // A phone connected: the number of the connection, 0 when the computer does not offer phones.
    std::uint32_t connected() {
        const std::lock_guard<std::mutex> lock(lock_);
        if (!offered_) {
            return 0;
        }
        const std::uint32_t number = ++last_;
        connections_[number];
        queue(MessageType::PhoneOpen, number, "{}");
        return number;
    }
    // False while the cable is behind: the phone is then not read.
    bool room() const {
        const std::lock_guard<std::mutex> lock(lock_);
        return out_.size() < kPhoneQueue;
    }
    void from_phone(std::uint32_t number, std::string_view bytes) {
        const std::lock_guard<std::mutex> lock(lock_);
        if (connections_.count(number) == 0) {
            return;
        }
        for (std::size_t at = 0; at < bytes.size(); at += kPhoneChunk) {
            queue(MessageType::PhoneData, number, "{\"d\":\"" + base64_of(bytes.substr(at, kPhoneChunk)) + "\"}");
        }
    }
    // What waits to be written to this phone.
    std::string for_phone(std::uint32_t number) {
        const std::lock_guard<std::mutex> lock(lock_);
        std::string out;
        const auto found = connections_.find(number);
        if (found != connections_.end()) {
            out.swap(found->second.towards);
        }
        return out;
    }
    // True when this connection has to be closed: once what was for the phone has been taken.
    bool ended(std::uint32_t number) const {
        const std::lock_guard<std::mutex> lock(lock_);
        const auto found = connections_.find(number);
        return found == connections_.end() || (found->second.closing && found->second.towards.empty());
    }
    // The phone went away.
    void disconnected(std::uint32_t number) {
        const std::lock_guard<std::mutex> lock(lock_);
        const auto found = connections_.find(number);
        if (found != connections_.end()) {
            const bool told = !found->second.closing;
            connections_.erase(found);
            if (told) {
                queue(MessageType::PhoneClose, number, "{}");
            }
        }
    }

    // ---- the cable ------------------------------------------------------------------------------------------------

    // The next frame to write, kept until written().
    std::optional<PhoneFrame> next() const {
        const std::lock_guard<std::mutex> lock(lock_);
        return out_.empty() ? std::nullopt : std::optional<PhoneFrame>(out_.front());
    }
    void written() {
        const std::lock_guard<std::mutex> lock(lock_);
        if (!out_.empty()) {
            out_.pop_front();
        }
    }

    // What there is to show. `host` is the address of the screen on its Wi-Fi, empty while it has none.
    PhoneView view(std::uint64_t now_ms, std::string_view host) const {
        const std::lock_guard<std::mutex> lock(lock_);
        PhoneView view;
        view.offered = offered_;
        view.control = control_;
        view.phones = phones_;
        view.note = note_;
        if (!window_.empty() && now_ms < window_ends_ms_) {
            view.open = true;
            view.left_s = static_cast<std::uint32_t>((window_ends_ms_ - now_ms + 999) / 1000);
            if (!host.empty()) {
                view.url = "synwave://phone?v=1&h=" + std::string(host) + "&p=" + std::to_string(kPhonePort) + window_;
            }
        }
        return view;
    }

private:
    struct Connection {
        std::string towards;
        bool closing = false;
    };

    // Only the letters of base64url: nothing else can get into the link of the QR.
    static bool plain(std::string_view text, std::size_t least, std::size_t most) {
        if (text.size() < least || text.size() > most) {
            return false;
        }
        for (char c : text) {
            if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) {
                return false;
            }
        }
        return true;
    }

    void read_state(const json::Value& doc, std::uint64_t now_ms) {
        const json::Value* control = doc.find("control");
        control_ = control != nullptr && control->kind == json::Value::Kind::Boolean && control->boolean;
        note_ = std::string(doc.string_at("note").substr(0, 16));
        window_.clear();
        const json::Value* window = doc.find("window");
        if (window != nullptr && window->kind == json::Value::Kind::Object) {
            const std::string_view id = window->string_at("id");
            const std::string_view secret = window->string_at("secret");
            const json::Value* left = window->find("left_s");
            if (plain(id, 8, 8) && plain(secret, 22, 22) && left != nullptr && left->kind == json::Value::Kind::Number && left->number > 0 &&
                left->number <= 600) {
                window_ = "&w=" + std::string(id) + "&s=" + std::string(secret);
                window_ends_ms_ = now_ms + static_cast<std::uint64_t>(left->number) * 1000;
            }
        }
        phones_.clear();
        const json::Value* list = doc.find("phones");
        if (list != nullptr && list->kind == json::Value::Kind::Array) {
            for (const json::Value& item : list->items) {
                const json::Value* connected = item.find("connected");
                if (phones_.size() < 8 && !item.string_at("id").empty()) {
                    phones_.push_back({std::string(item.string_at("id")), std::string(item.string_at("name").substr(0, 40)),
                                       connected != nullptr && connected->boolean});
                }
            }
        }
    }

    void ask(std::string payload) {
        const std::lock_guard<std::mutex> lock(lock_);
        if (offered_) {
            queue(MessageType::PhoneAsk, 0, std::move(payload));
        }
    }
    void queue(MessageType type, std::uint32_t connection, std::string payload) { out_.push_back({type, connection, std::move(payload)}); }
    void clear() {
        offered_ = false;
        connections_.clear();
        out_.clear();
        window_.clear();
        phones_.clear();
        note_.clear();
    }

    mutable std::mutex lock_;
    std::map<std::uint32_t, Connection> connections_;
    std::deque<PhoneFrame> out_;
    std::vector<PairedPhone> phones_;
    std::string window_;  // the window and its secret, as they go into the link
    std::string note_;
    std::uint64_t window_ends_ms_ = 0;
    std::uint32_t last_ = 0;
    bool offered_ = false;
    bool control_ = false;
};

}  // namespace synwave::hmi
