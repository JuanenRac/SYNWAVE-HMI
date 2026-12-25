// =============================================================================
// SYNWAVE - core/languages.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The language of a station: the codes of ETSI TS 101 756 (every European one and the other international ones of the
// table). Names are in Latin letters, the same in the eight languages of the screen: they are data of the multiplex.
#pragma once

#include <cstddef>
#include <string>

namespace synwave::hmi {

struct StationLanguage {
    int code;
    const char* name;
};

// The nine offered first are the usual ones here; then the other European ones and the rest, each by name.
inline constexpr StationLanguage kStationLanguages[] = {
    {0x0A, "Español"}, {0x03, "Català"}, {0x0D, "Euskara"}, {0x13, "Galego"}, {0x09, "English"}, {0x0F, "Français"},
    {0x08, "Deutsch"}, {0x21, "Português"}, {0x15, "Italiano"},
    // Europe
    {0x01, "Albanian"}, {0x02, "Breton"}, {0x04, "Croatian"}, {0x06, "Czech"}, {0x07, "Danish"}, {0x1D, "Dutch"},
    {0x0B, "Esperanto"}, {0x0C, "Estonian"}, {0x0E, "Faroese"}, {0x27, "Finnish"}, {0x2A, "Flemish"}, {0x10, "Frisian"},
    {0x12, "Gaelic"}, {0x1B, "Hungarian"}, {0x14, "Icelandic"}, {0x11, "Irish"}, {0x17, "Latin"}, {0x18, "Latvian"},
    {0x1A, "Lithuanian"}, {0x19, "Luxembourgish"}, {0x1C, "Maltese"}, {0x1E, "Norwegian"}, {0x1F, "Occitan"},
    {0x20, "Polish"}, {0x22, "Romanian"}, {0x23, "Romansh"}, {0x16, "Sami"}, {0x24, "Serbian"}, {0x25, "Slovak"},
    {0x26, "Slovene"}, {0x28, "Swedish"}, {0x29, "Turkish"}, {0x2B, "Walloon"}, {0x05, "Welsh"},
    // the rest of the table
    {0x7F, "Amharic"}, {0x7E, "Arabic"}, {0x7D, "Armenian"}, {0x7C, "Assamese"}, {0x7B, "Azerbaijani"}, {0x7A, "Bambara"},
    {0x79, "Belarusian"}, {0x78, "Bengali"}, {0x77, "Bulgarian"}, {0x76, "Burmese"}, {0x75, "Chinese"}, {0x74, "Chuvash"},
    {0x73, "Dari"}, {0x72, "Fulani"}, {0x71, "Georgian"}, {0x70, "Greek"}, {0x6F, "Gujarati"}, {0x6E, "Guarani"},
    {0x6D, "Hausa"}, {0x6C, "Hebrew"}, {0x6B, "Hindi"}, {0x6A, "Indonesian"}, {0x69, "Japanese"}, {0x68, "Kannada"},
    {0x67, "Kazakh"}, {0x66, "Khmer"}, {0x65, "Korean"}, {0x64, "Lao"}, {0x63, "Macedonian"}, {0x62, "Malagasy"},
    {0x61, "Malaysian"}, {0x5F, "Marathi"}, {0x60, "Moldavian"}, {0x5E, "Ndebele"}, {0x5D, "Nepali"}, {0x5C, "Odia"},
    {0x5B, "Papiamento"}, {0x58, "Pashto"}, {0x5A, "Persian"}, {0x59, "Punjabi"}, {0x57, "Quechua"}, {0x56, "Russian"},
    {0x55, "Rusyn"}, {0x54, "Serbo-Croat"}, {0x53, "Shona"}, {0x52, "Sinhala"}, {0x51, "Somali"}, {0x50, "Sranan Tongo"},
    {0x4F, "Swahili"}, {0x4E, "Tajik"}, {0x4D, "Tamil"}, {0x4C, "Tatar"}, {0x4B, "Telugu"}, {0x4A, "Thai"},
    {0x49, "Ukrainian"}, {0x48, "Urdu"}, {0x47, "Uzbek"}, {0x46, "Vietnamese"}, {0x45, "Zulu"},
    // none said
    {0x00, "-"},
};
inline constexpr std::size_t kStationLanguageCount = sizeof kStationLanguages / sizeof kStationLanguages[0];

// The lines of the list, and a last one for a code the table does not have so that it is never changed by saving.
inline std::string station_language_options(int chosen) {
    std::string out;
    bool known = false;
    for (const StationLanguage& language : kStationLanguages) {
        out += (out.empty() ? "" : "\n") + std::string(language.name);
        known = known || language.code == chosen;
    }
    if (!known && chosen >= 0) {
        out += "\n# " + std::to_string(chosen);
    }
    return out;
}

inline std::size_t station_language_line(int chosen) {
    for (std::size_t i = 0; i < kStationLanguageCount; ++i) {
        if (kStationLanguages[i].code == chosen) {
            return i;
        }
    }
    return chosen >= 0 ? kStationLanguageCount : kStationLanguageCount - 1;
}

inline int station_language_code(std::size_t line, int was) {
    return line < kStationLanguageCount ? kStationLanguages[line].code : was;
}

}  // namespace synwave::hmi
