// =============================================================================
// SYNWAVE - core/card_file.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// A small file of the microSD card written whole or not at all, and read back. The new text goes to "<name>.tmp", is read
// back and only then takes the place of the old file, which stays as "<name>.bak" in between: the card (FAT) cannot
// rename over a file that exists. A cut between the two steps leaves the old text in "<name>.bak", which the read takes.
// Standard C files only: tested on a computer.
#pragma once

#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>

#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif

namespace synwave::hmi::card {

constexpr std::size_t kMaxFile = 16 * 1024;

// Why a card was not mounted, from the code of the mount. No answer: there is none. It answers and no file system can be
// mounted (ESP_FAIL): a format that is not read. Anything else: it could not be read.
enum class MountFault { NoCard, Format, Unreadable };

constexpr MountFault mount_fault(int code) {
    if (code == 0x107 || code == 0x105) return MountFault::NoCard;  // ESP_ERR_TIMEOUT, ESP_ERR_NOT_FOUND
    return code == -1 ? MountFault::Format : MountFault::Unreadable;  // -1: ESP_FAIL
}

enum class Read { Ok, NoFile, TooBig, Failed };

namespace detail {

inline Read read_one(const std::string& path, std::string& out) {
    out.clear();
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return Read::NoFile;
    }
    char piece[256];
    std::size_t got = 0;
    while (out.size() <= kMaxFile && (got = std::fread(piece, 1, sizeof piece, file)) > 0) {
        out.append(piece, got);
    }
    const bool failed = std::ferror(file) != 0;
    std::fclose(file);
    if (failed) {
        return Read::Failed;
    }
    return out.size() > kMaxFile ? Read::TooBig : Read::Ok;
}

inline bool flushed(std::FILE* file) {
    if (std::fflush(file) != 0) {
        return false;
    }
#if defined(_WIN32)
    return _commit(_fileno(file)) == 0;
#else
    return fsync(fileno(file)) == 0;
#endif
}

}  // namespace detail

inline Read read_file(const std::string& path, std::string& out) {
    const Read main = detail::read_one(path, out);
    return main == Read::NoFile ? detail::read_one(path + ".bak", out) : main;
}

inline bool write_file(const std::string& path, std::string_view text) {
    const std::string next = path + ".tmp";
    const std::string old = path + ".bak";
    if (text.size() > kMaxFile) {
        return false;
    }
    std::FILE* file = std::fopen(next.c_str(), "wb");
    if (file == nullptr) {
        return false;
    }
    const bool written = std::fwrite(text.data(), 1, text.size(), file) == text.size() && detail::flushed(file);
    const bool closed = std::fclose(file) == 0;
    std::string back;
    if (!written || !closed || detail::read_one(next, back) != Read::Ok || back != text) {
        std::remove(next.c_str());
        return false;
    }
    std::FILE* present = std::fopen(path.c_str(), "rb");
    const bool had = present != nullptr;
    if (had) {
        std::fclose(present);
        std::remove(old.c_str());
        if (std::rename(path.c_str(), old.c_str()) != 0) {
            std::remove(next.c_str());
            return false;
        }
    }
    if (std::rename(next.c_str(), path.c_str()) != 0) {
        if (had) {
            std::rename(old.c_str(), path.c_str());
        }
        std::remove(next.c_str());
        return false;
    }
    std::remove(old.c_str());
    return true;
}

}  // namespace synwave::hmi::card
