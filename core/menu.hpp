// =============================================================================
// SYNWAVE - core/menu.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The pages of the screen and how one gets to each: five groups on the left, the other pages inside them. What belongs
// only to FM or only to DAB is left out first by what the factory made the equipment for (core/equipment.hpp) and then by
// what it is switched on for now. "Show all" brings back what the mode leaves out; what the factory left out it only
// shows as not available. Without a profile, and with a mode that is not known or with nothing switched on, everything
// is offered.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "equipment.hpp"

namespace synwave::hmi {

enum class Page {
    Status, Transmitter, Power, Fm, Dab, Alarms, Config, Network, System, Update, Settings, Stations, Setup, History, Rds, Level, Outputs,
    Signal, Rf, Maintenance, Processor, Audio, About
};
constexpr std::size_t kPages = static_cast<std::size_t>(Page::About) + 1;

// What the transmitter is set to do, a sum of these; 0 nothing switched on, -1 not said.
constexpr int kModeFm = 1;
constexpr int kModeDab = 2;

// The groups on the left, from top to bottom.
constexpr Page kRail[] = {Page::Status, Page::Signal, Page::Rf, Page::Alarms, Page::Maintenance};

struct MenuEntry {
    Page page;
    Page parent;  // where it is opened from
    int needs;    // the mode it belongs to; 0: every one
};

// Every page that is not a group. A page inside Signal, Rf or Maintenance has its button there.
constexpr MenuEntry kMenuEntries[] = {
    {Page::Fm, Page::Signal, kModeFm},
    {Page::Rds, Page::Signal, kModeFm},
    {Page::Stations, Page::Signal, 0},
    {Page::Dab, Page::Signal, kModeDab},
    {Page::Outputs, Page::Signal, 0},
    {Page::Processor, Page::Signal, 0},
    {Page::Audio, Page::Signal, 0},
    {Page::Transmitter, Page::Rf, 0},
    {Page::Power, Page::Rf, 0},
    {Page::History, Page::Rf, 0},
    {Page::Level, Page::Power, 0},
    {Page::Config, Page::Maintenance, 0},
    {Page::Network, Page::Maintenance, 0},
    {Page::System, Page::Maintenance, 0},
    {Page::Update, Page::Maintenance, 0},
    {Page::Settings, Page::Maintenance, 0},
    {Page::Setup, Page::Maintenance, 0},
    {Page::About, Page::Maintenance, 0},
};

enum class Offer { Hidden, Shown, Unavailable };

// `made`: the factory profile has it. What it has not is at most shown as not available.
constexpr Offer offer_of(bool made, int needs, int modes, bool all) {
    if (!made) {
        return all ? Offer::Unavailable : Offer::Hidden;
    }
    return needs == 0 || all || modes <= 0 || (modes & needs) != 0 ? Offer::Shown : Offer::Hidden;
}

constexpr bool on_rail(Page page) {
    for (const Page group : kRail) {
        if (group == page) {
            return true;
        }
    }
    return false;
}

constexpr const MenuEntry* entry_of(Page page) {
    for (const MenuEntry& entry : kMenuEntries) {
        if (entry.page == page) {
            return &entry;
        }
    }
    return nullptr;
}

// Without a profile (null) the equipment has everything.
inline bool factory_has(const FactoryProfile* profile, Page page) {
    if (profile == nullptr) {
        return true;
    }
    switch (page) {
        case Page::Fm: return profile->features.fm;
        case Page::Rds: return profile->features.rds;
        case Page::Dab: return profile->features.dab;
        default: return true;
    }
}

inline Offer page_offer(Page page, const FactoryProfile* profile, int modes, bool all) {
    const MenuEntry* entry = entry_of(page);
    return offer_of(factory_has(profile, page), entry == nullptr ? 0 : entry->needs, modes, all);
}

// The group lit on the left while this page is open.
constexpr Page rail_of(Page page) {
    for (std::size_t i = 0; i < kPages && !on_rail(page); ++i) {
        const MenuEntry* entry = entry_of(page);
        if (entry == nullptr) {
            break;
        }
        page = entry->parent;
    }
    return page;
}

// The page where what an alarm is about can be seen, from the words of its code and of its source; nothing when they
// do not say. An alarm of something hidden by the mode leads there all the same.
inline std::optional<Page> alarm_page(std::string_view code, std::string_view source) {
    std::string words = "_";
    for (const std::string_view part : {code, source}) {
        for (const char c : part) {
            const char low = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
            words += (low >= 'a' && low <= 'z') ? low : '_';
        }
        words += '_';
    }
    const auto says = [&words](const char* word) { return words.find(std::string("_") + word + "_") != std::string::npos; };
    if (says("rds")) return Page::Rds;
    if (says("dab") || says("eti") || says("edi") || says("mux") || says("ensemble")) return Page::Dab;
    if (says("fm") || says("mpx") || says("pilot")) return Page::Fm;
    if (says("pa") || says("psu") || says("fan") || says("vswr") || says("supply") || says("temperature")) return Page::Power;
    if (says("rf")) return Page::Transmitter;
    return std::nullopt;
}

}  // namespace synwave::hmi
