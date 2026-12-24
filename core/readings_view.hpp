// =============================================================================
// SYNWAVE - core/readings_view.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The words of a reading on the screen: its name, its value and what has to be said about it. A reading without a value
// is shown as a dash, never as 0, and one that does not come from hardware is marked as simulated.
#pragma once

#include <array>
#include <string>
#include <string_view>

#include "catalog_data.hpp"
#include "detail.hpp"
#include "screen_text.hpp"

namespace synwave::hmi {

constexpr std::size_t kMaxTileValues = 4;

// The name in the language of the screen; an id that the catalog of the screen does not have is shown as it came.
inline std::string quantity_name(std::string_view id, int language) {
    const std::size_t lang = language >= 0 && language < static_cast<int>(kLanguages.size()) ? static_cast<std::size_t>(language) : 0;
    for (const QuantityName& quantity : kQuantityNames) {
        if (quantity.id == id) {
            return quantity.name[lang];
        }
    }
    return std::string(id);
}

// The name of a state of the unit ("TX_ACTIVE"...) in the language of the screen; empty for one the catalog does not
// know, which is shown as the server writes it.
inline std::string state_name(std::string_view id, int language) {
    const std::size_t lang = language >= 0 && language < static_cast<int>(kLanguages.size()) ? static_cast<std::size_t>(language) : 0;
    for (const QuantityName& state : kStateNames) {
        if (state.id == id) {
            return state.name[lang];
        }
    }
    return {};
}

// The name of a group of quantities ("pa", "psu"...) in the language of the screen.
inline std::string group_name(std::string_view id, int language) {
    const std::size_t lang = language >= 0 && language < static_cast<int>(kLanguages.size()) ? static_cast<std::size_t>(language) : 0;
    for (const QuantityName& group : kGroupNames) {
        if (group.id == id) {
            return group.name[lang];
        }
    }
    return std::string(id);
}

// The parts of the page of the amplifier and the power, each with the groups it shows.
struct PowerPart {
    std::string_view title;  // a group of the catalog
    std::array<std::string_view, 2> groups;
};

inline constexpr std::array<PowerPart, 4> kPowerParts{{
    {"pa", {"pa.", "pa."}},
    {"psu", {"psu.", "supply."}},
    {"thermal", {"thermal.", "fans."}},
    {"frequency", {"frequency.", "system."}},
}};

inline bool in_part(const Reading& r, const PowerPart& part) {
    const std::string_view id = r.id;
    for (const std::string_view prefix : part.groups) {
        if (id.substr(0, prefix.size()) == prefix) {
            return true;
        }
    }
    return false;
}

inline std::string reading_value(const Reading& r, int language) {
    if (r.value.empty()) {
        return "-";
    }
    if (r.flag) {
        return text(r.value == "true" ? Text::yes : Text::word_no, language);
    }
    return r.value;
}

// Empty only for a valid reading of hardware.
inline std::string reading_note(const Reading& r, int language) {
    std::string note;
    if (r.quality != "VALID") {
        const Text word = r.quality == "STALE"          ? Text::q_stale
                          : r.quality == "SENSOR_FAULT" ? Text::q_sensor
                          : r.quality == "OUT_OF_RANGE" ? Text::q_range
                          : r.quality == "SATURATED"    ? Text::q_saturated
                          : r.quality == "INVALID"      ? Text::q_invalid
                                                        : Text::unread;
        note = text(word, language);
    }
    if (!r.hardware) {
        note += (note.empty() ? "" : " - ") + std::string(text(Text::simulated, language));
    }
    return note;
}

struct Tile {
    std::string value;
    std::string note;
    bool warn = false;
};

// The tile of one quantity: the values of its instances side by side, and the first thing to be said about them.
inline Tile tile_of(const Details& d, std::string_view id, int language) {
    Tile tile;
    const auto found = readings_of(d, id);
    if (found.empty()) {
        tile.value = "-";
        tile.note = text(Text::not_reported, language);
        tile.warn = true;
        return tile;
    }
    const Reading* told = found.front();
    for (std::size_t i = 0; i < found.size(); ++i) {
        if (i < kMaxTileValues) {
            tile.value += (i == 0 ? "" : " / ") + reading_value(*found[i], language);
        }
        if (told->quality == "VALID" && found[i]->quality != "VALID") {
            told = found[i];
        }
        tile.warn = tile.warn || found[i]->quality != "VALID" || !found[i]->hardware;
    }
    if (found.size() > kMaxTileValues) {
        tile.value += " ...";
    }
    tile.note = reading_note(*told, language);
    return tile;
}

}  // namespace synwave::hmi
