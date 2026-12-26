// =============================================================================
// SYNWAVE - core/usb_api.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The API of the server over the USB link (docs/USB_PROTOCOL.md, messages 32 to 35): the requests the pages make and
// the live data they follow, cut into frames and put together again. The program on the compute module passes them to
// the server, which decides what is allowed; the screen holds no address and no token of its own.
// The task that reads the server and the task that owns the port both use this object, so it is locked inside.
// It owns no port and no clock: times are milliseconds given by the caller.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json.hpp"
#include "protocol.hpp"

namespace synwave::hmi::usb {

constexpr std::size_t kMaxBody = 32 * 1024;       // of a request: the whole RDS settings go back in one
constexpr std::size_t kBodyPiece = 600;           // of the body in one frame, so that it fits whatever it escapes to
constexpr std::size_t kMaxWaiting = 4;            // requests at once, as the computer takes them
constexpr std::uint64_t kReadTimeoutMs = 4000;    // without a new part of the answer to a question
constexpr std::uint64_t kOrderTimeoutMs = 11000;  // of an order: the computer waits 10 s for the server
constexpr std::size_t kMaxLiveEvent = 16 * 1024;

// What the computer said it offers, in HELLO_ACK.
struct Offer {
    bool linked = false;
    bool api = false;    // requests to the API
    bool token = false;  // with its own token where the screen sends none
    bool live = false;   // events and levels
    bool audio = false;  // the sound of a point of the audio path
    // The pages work: the screen holds no token, so the computer must put its own.
    bool pages() const { return linked && api && token; }
};

// An answer of the computer. `status` 0: no answer of the server; `error` says why.
struct Reply {
    int status = 0;
    std::string error;
    std::string body;
    bool too_long = false;  // longer than the caller takes
};

struct Outgoing {
    MessageType type;
    std::uint32_t id = 0;
    std::string payload;
};

// Where `body` may be cut: not inside a UTF-8 character.
inline std::size_t cut_at(std::string_view body, std::size_t at, std::size_t most) {
    std::size_t end = body.size() - at <= most ? body.size() : at + most;
    while (end < body.size() && end > at + 1 && (static_cast<unsigned char>(body[end]) & 0xC0) == 0x80) {
        --end;
    }
    return end;
}

class Channel {
public:
    // ---- the link -----------------------------------------------------------------------------------------------

    // A new session with the computer.
    void offer(const Offer& given) {
        const std::lock_guard<std::mutex> lock(lock_);
        drop_locked("link_lost");
        offer_ = given;
        offer_.linked = true;
        ++session_;
    }

    void lost() {
        const std::lock_guard<std::mutex> lock(lock_);
        if (offer_.linked) {
            ++session_;
        }
        offer_ = Offer();
        drop_locked("link_lost");
    }

    Offer now() const {
        const std::lock_guard<std::mutex> lock(lock_);
        return offer_;
    }
    // Changes with every greeting and every loss: what was read before is of another session.
    std::uint32_t session() const {
        const std::lock_guard<std::mutex> lock(lock_);
        return session_;
    }

    // The frames waiting to be written.
    std::vector<Outgoing> drain() {
        const std::lock_guard<std::mutex> lock(lock_);
        std::vector<Outgoing> out;
        out.swap(outbox_);
        return out;
    }

    // API_RESPONSE.
    void response(std::uint32_t id, std::string_view payload, std::uint64_t now_ms) {
        const std::lock_guard<std::mutex> lock(lock_);
        const auto found = waiting_.find(id);
        if (found == waiting_.end() || found->second.done) {
            return;
        }
        Waiting& w = found->second;
        const auto doc = json::parse(payload);
        const json::Value* status = doc ? doc->find("status") : nullptr;
        if (status == nullptr || status->kind != json::Value::Kind::Number) {
            return fail(w, "bad_answer");
        }
        if (status->number == 0) {
            return fail(w, std::string(doc->string_at("error")));
        }
        const json::Value* part = doc->find("part");
        const json::Value* more = doc->find("more");
        // a part that is missing cannot be told from a whole answer any other way
        if (part == nullptr || part->kind != json::Value::Kind::Number || part->number != static_cast<double>(w.next_part)) {
            return fail(w, "bad_answer");
        }
        ++w.next_part;
        w.heard_ms = now_ms;
        w.reply.status = static_cast<int>(status->number);
        const std::string_view piece = doc->string_at("body");
        if (w.reply.body.size() + piece.size() > w.most) {
            w.reply.too_long = true;
            w.reply.body.clear();
        } else if (!w.reply.too_long) {
            w.reply.body.append(piece);
        }
        w.done = !(more != nullptr && more->kind == json::Value::Kind::Boolean && more->boolean);
    }

    // LIVE.
    void live(std::uint32_t id, std::string_view payload) {
        const std::lock_guard<std::mutex> lock(lock_);
        if (id == 0 || id != live_id_) {
            return;
        }
        const auto doc = json::parse(payload);
        if (!doc) {
            return;
        }
        if (doc->find("ended") != nullptr) {
            live_ended_ = true;
            return;
        }
        const json::Value* part = doc->find("part");
        const json::Value* more = doc->find("more");
        const int number = part != nullptr && part->kind == json::Value::Kind::Number ? static_cast<int>(part->number) : -1;
        if (number == 0) {
            live_part_ = 0;
            live_text_.clear();
        }
        if (number < 0 || number != live_part_ || live_text_.size() >= kMaxLiveEvent) {
            live_part_ = -1;  // a part was left out: wait for the next whole message
            return;
        }
        live_text_.append(doc->string_at("data"));
        ++live_part_;
        if (more != nullptr && more->kind == json::Value::Kind::Boolean && more->boolean) {
            return;
        }
        live_ready_.swap(live_text_);
        live_has_ = true;
        live_text_.clear();
        live_part_ = -1;
    }

    // ---- the pages ----------------------------------------------------------------------------------------------

    // Queues one request. `authorization` is empty unless a person signed in. 0: it cannot be asked now.
    std::uint32_t request(std::string_view method, std::string_view path, std::string_view authorization, std::string_view body,
                          std::size_t most, std::uint64_t now_ms) {
        const std::lock_guard<std::mutex> lock(lock_);
        if (!offer_.pages() || body.size() > kMaxBody || waiting_.size() >= kMaxWaiting) {
            return 0;
        }
        const std::uint32_t id = next_id();
        Waiting& w = waiting_[id];
        w.most = most;
        w.heard_ms = now_ms;
        w.timeout_ms = method == "GET" ? kReadTimeoutMs : kOrderTimeoutMs;
        std::size_t at = 0;
        bool first = true;
        do {
            const std::size_t end = cut_at(body, at, kBodyPiece);
            std::string payload = "{";
            if (first) {
                payload += "\"method\":" + json::quote(method) + ",\"path\":" + json::quote(path) + ",";
                if (!authorization.empty()) {
                    payload += "\"authorization\":" + json::quote(authorization) + ",";
                }
            }
            payload += "\"body\":" + json::quote(body.substr(at, end - at)) + ",\"more\":" + (end < body.size() ? "true}" : "false}");
            outbox_.push_back({MessageType::ApiRequest, id, std::move(payload)});
            at = end;
            first = false;
        } while (at < body.size());
        return id;
    }

    // True once the request is over, with its answer or with why there is none. It is forgotten then.
    bool take(std::uint32_t id, std::uint64_t now_ms, Reply& out) {
        const std::lock_guard<std::mutex> lock(lock_);
        const auto found = waiting_.find(id);
        if (found == waiting_.end()) {
            out = Reply();
            out.error = "link_lost";
            return true;
        }
        Waiting& w = found->second;
        if (!w.done && now_ms > w.heard_ms && now_ms - w.heard_ms > w.timeout_ms) {
            fail(w, "timeout");
        }
        if (!w.done) {
            return false;
        }
        out = std::move(w.reply);
        waiting_.erase(found);
        return true;
    }

    // Follows "events" or "levels". 0: the computer does not give live data. A new call replaces the one before.
    std::uint32_t subscribe(std::string_view topic, std::string_view authorization, int rate) {
        const std::lock_guard<std::mutex> lock(lock_);
        if (!offer_.pages() || !offer_.live) {
            return 0;
        }
        live_id_ = next_id();
        live_ended_ = false;
        live_has_ = false;
        live_part_ = -1;
        live_text_.clear();
        std::string payload = "{\"topic\":" + json::quote(topic) + ",\"rate\":" + std::to_string(rate);
        if (!authorization.empty()) {
            payload += ",\"authorization\":" + json::quote(authorization);
        }
        outbox_.push_back({MessageType::Subscribe, live_id_, payload + "}"});
        return live_id_;
    }

    void unsubscribe() {
        const std::lock_guard<std::mutex> lock(lock_);
        if (live_id_ == 0) {
            return;
        }
        live_id_ = 0;
        live_has_ = false;
        if (offer_.linked) {
            outbox_.push_back({MessageType::Subscribe, next_id(), "{\"topic\":\"none\"}"});
        }
    }

    // The newest whole message of the subscription, once. False when nothing new came.
    bool take_live(std::uint32_t id, std::string& out) {
        const std::lock_guard<std::mutex> lock(lock_);
        if (id == 0 || id != live_id_ || !live_has_) {
            return false;
        }
        out.swap(live_ready_);
        live_has_ = false;
        return true;
    }

    // The subscription is over: ended by the computer, or of a session that is gone.
    bool live_over(std::uint32_t id) const {
        const std::lock_guard<std::mutex> lock(lock_);
        return id == 0 || id != live_id_ || live_ended_;
    }

private:
    struct Waiting {
        Reply reply;
        std::size_t most = 0;
        std::uint64_t heard_ms = 0;
        std::uint64_t timeout_ms = kReadTimeoutMs;
        int next_part = 0;
        bool done = false;
    };

    static void fail(Waiting& w, std::string why) {
        w.reply = Reply();
        w.reply.error = std::move(why);
        w.done = true;
    }

    // An identifier is used once, so that an order is never sent twice.
    std::uint32_t next_id() {
        if (++last_id_ == 0) {
            ++last_id_;
        }
        return last_id_;
    }

    void drop_locked(const char* why) {
        for (auto& [id, w] : waiting_) {
            if (!w.done) {
                fail(w, why);
            }
        }
        outbox_.clear();  // nothing asked before is sent after
        live_id_ = 0;
        live_has_ = false;
    }

    mutable std::mutex lock_;
    Offer offer_;
    std::uint32_t session_ = 0;
    std::uint32_t last_id_ = 0;
    std::map<std::uint32_t, Waiting> waiting_;
    std::vector<Outgoing> outbox_;
    std::uint32_t live_id_ = 0;
    bool live_ended_ = false;
    bool live_has_ = false;
    int live_part_ = -1;
    std::string live_text_;
    std::string live_ready_;
};

}  // namespace synwave::hmi::usb
