// =============================================================================
// SYNWAVE - core/lists.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The lists the screen shows a page at a time: stations (programs), audio inputs (streams) and alarms. The same code
// turns an answer of SYNWAVE-SERVER into rows at both ends: the screen on the network and synwave-hmi-link, which sends
// them over USB (VIEW, PAGE_REQ and PAGE of docs/USB_PROTOCOL.md). A list is shown, never acted on by these rows alone.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json.hpp"

namespace synwave::hmi {

enum class ListKind { None, Stations, Inputs, Alarms };

constexpr std::size_t kMaxRows = 20;      // of one PAGE
constexpr std::size_t kScreenRows = 8;    // the screen asks for these
constexpr std::size_t kMaxRowText = 48;   // so that a full page fits in a frame

struct ListRow {
    std::string id;
    std::string title;
    std::string text;   // what it is, in words of the server
    std::string state;  // what it does now, in words of the server
    std::string chosen; // stations: the source a person chose (auto, primary, backup, emergency)
    int level = 0;      // 0 nothing to tell, 1 a warning, 2 bad
};

struct ListPage {
    ListKind kind = ListKind::None;
    std::size_t offset = 0;
    std::size_t total = 0;
    std::vector<ListRow> rows;
};

inline const char* name_of(ListKind kind) {
    switch (kind) {
        case ListKind::Stations: return "stations";
        case ListKind::Inputs: return "inputs";
        case ListKind::Alarms: return "alarms";
        default: return "none";
    }
}

inline ListKind list_of(std::string_view name) {
    for (const ListKind kind : {ListKind::Stations, ListKind::Inputs, ListKind::Alarms}) {
        if (name == name_of(kind)) {
            return kind;
        }
    }
    return ListKind::None;
}

// The route of the server that holds the list, or empty.
inline const char* path_of(ListKind kind) {
    switch (kind) {
        case ListKind::Stations: return "/api/v1/programs";
        case ListKind::Inputs: return "/api/v1/streams";
        case ListKind::Alarms: return "/api/v1/alarms";
        default: return "";
    }
}

namespace lists {

// At most `kMaxRowText` bytes, without cutting a UTF-8 letter; control characters become spaces.
inline std::string short_text(std::string_view text) {
    std::size_t end = std::min(text.size(), kMaxRowText);
    while (end < text.size() && end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
        --end;
    }
    std::string out(text.substr(0, end));
    for (char& c : out) {
        if (static_cast<unsigned char>(c) < 0x20) {
            c = ' ';
        }
    }
    return out;
}

inline bool number_in(const json::Value* value, std::size_t& out) {
    if (value == nullptr || value->kind != json::Value::Kind::Number || !(value->number >= 0 && value->number <= 1e6)) {
        return false;
    }
    out = static_cast<std::size_t>(value->number);
    return true;
}

inline std::optional<ListRow> row_of(ListKind kind, const json::Value& item) {
    ListRow row;
    if (kind == ListKind::Stations) {
        row.id = short_text(item.string_at("id"));
        row.title = short_text(item.string_at("name"));
        row.text = short_text(item.string_at("kind"));
        row.state = short_text(item.string_at("source"));
        row.chosen = short_text(item.string_at("selected"));
        row.level = row.state == "none" ? 2 : (row.state == "backup" || row.state == "emergency" ? 1 : 0);
    } else if (kind == ListKind::Inputs) {
        row.id = short_text(item.string_at("id"));
        row.title = short_text(item.string_at("name"));
        row.text = short_text(std::string(item.string_at("kind")) + "  " + std::string(item.string_at("address")));
        row.state = short_text(item.string_at("state"));
        row.level = row.state == "ok" ? 0 : (row.state == "blocked" ? 1 : 2);
    } else {
        const json::Value* active = item.find("active");
        if (active == nullptr || active->kind != json::Value::Kind::Boolean) {
            return std::nullopt;
        }
        row.id = short_text(item.string_at("alarm_id"));
        row.title = short_text(item.string_at("code"));
        row.text = short_text(item.string_at("severity"));
        row.state = short_text(item.string_at("updated_at").substr(0, 16));
        const std::string_view severity = item.string_at("severity");
        row.level = !active->boolean ? 0 : (severity == "CRITICAL" || severity == "ERROR" ? 2 : 1);
    }
    if (row.title.empty()) {
        return std::nullopt;
    }
    return row;
}

}  // namespace lists

// One page of the answer of the server; nullopt when it cannot be read, which is shown as not available, never as empty.
inline std::optional<ListPage> page_from_server(ListKind kind, std::string_view body, std::size_t offset,
                                                std::size_t limit) {
    const std::optional<json::Value> doc = json::parse(body);
    if (kind == ListKind::None || !doc || doc->string_at("status") != "ok") {
        return std::nullopt;
    }
    const json::Value* data = doc->find("data");
    const char* key = kind == ListKind::Stations ? "programs" : (kind == ListKind::Inputs ? "streams" : "alarms");
    const json::Value* list = data != nullptr ? data->find(key) : nullptr;
    if (list == nullptr || list->kind != json::Value::Kind::Array) {
        return std::nullopt;
    }
    ListPage page;
    page.kind = kind;
    page.offset = offset;
    limit = std::min(limit, kMaxRows);
    for (const json::Value& item : list->items) {
        std::optional<ListRow> row = lists::row_of(kind, item);
        if (!row) {
            continue;
        }
        if (page.total >= offset && page.rows.size() < limit) {
            page.rows.push_back(std::move(*row));
        }
        ++page.total;
    }
    return page;
}

inline std::string view_json(ListKind kind) { return "{\"view\":" + json::quote(name_of(kind)) + ",\"item\":null}"; }

inline std::string page_request_json(ListKind kind, std::size_t offset, std::size_t limit) {
    return "{\"list\":" + json::quote(name_of(kind)) + ",\"offset\":" + std::to_string(offset) +
           ",\"limit\":" + std::to_string(limit) + "}";
}

struct PageRequest {
    ListKind kind = ListKind::None;
    std::size_t offset = 0;
    std::size_t limit = kScreenRows;
};

inline std::optional<PageRequest> parse_page_request(std::string_view payload) {
    const std::optional<json::Value> doc = json::parse(payload);
    if (!doc) {
        return std::nullopt;
    }
    PageRequest request;
    request.kind = list_of(doc->string_at("list"));
    if (request.kind == ListKind::None || !lists::number_in(doc->find("offset"), request.offset) ||
        !lists::number_in(doc->find("limit"), request.limit) || request.limit == 0) {
        return std::nullopt;
    }
    request.limit = std::min(request.limit, kMaxRows);
    return request;
}

// The answer of a list that cannot be given.
inline std::string page_error_json(ListKind kind) {
    return "{\"list\":" + json::quote(name_of(kind)) + ",\"error\":\"unavailable\"}";
}

inline std::string to_json(const ListPage& page) {
    std::string out = "{\"list\":" + json::quote(name_of(page.kind)) + ",\"offset\":" + std::to_string(page.offset) +
                      ",\"total\":" + std::to_string(page.total) + ",\"rows\":[";
    bool first = true;
    for (const ListRow& row : page.rows) {
        out += first ? "{" : ",{";
        first = false;
        out += "\"id\":" + json::quote(row.id) + ",\"title\":" + json::quote(row.title) + ",\"text\":" +
               json::quote(row.text) + ",\"state\":" + json::quote(row.state) + ",\"chosen\":" + json::quote(row.chosen) +
               ",\"level\":" + std::to_string(row.level) + "}";
    }
    return out + "]}";
}

// The rows of a PAGE; nullopt for one that says it is not available or cannot be read.
inline std::optional<ListPage> page_from_json(std::string_view payload) {
    const std::optional<json::Value> doc = json::parse(payload);
    if (!doc) {
        return std::nullopt;
    }
    ListPage page;
    page.kind = list_of(doc->string_at("list"));
    const json::Value* rows = doc->find("rows");
    if (page.kind == ListKind::None || rows == nullptr || rows->kind != json::Value::Kind::Array ||
        rows->items.size() > kMaxRows || !lists::number_in(doc->find("offset"), page.offset) ||
        !lists::number_in(doc->find("total"), page.total)) {
        return std::nullopt;
    }
    for (const json::Value& item : rows->items) {
        ListRow row;
        row.id = lists::short_text(item.string_at("id"));
        row.title = lists::short_text(item.string_at("title"));
        row.text = lists::short_text(item.string_at("text"));
        row.state = lists::short_text(item.string_at("state"));
        row.chosen = lists::short_text(item.string_at("chosen"));
        std::size_t level = 0;
        if (lists::number_in(item.find("level"), level) && level <= 2) {
            row.level = static_cast<int>(level);
        }
        page.rows.push_back(std::move(row));
    }
    return page;
}

// What the screen knows of the list it asked for.
enum class ListState { Idle, Waiting, Ready, Unavailable };

}  // namespace synwave::hmi
