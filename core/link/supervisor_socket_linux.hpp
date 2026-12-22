// =============================================================================
// SYNWAVE - core/link/supervisor_socket_linux.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The supervisor channel on Linux: a local (Unix domain) stream socket, one connection for each order.
#pragma once

#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>

#include "supervisor_link.hpp"

namespace synwave::hmi {

class UnixSocketChannel final : public SupervisorChannel {
public:
    UnixSocketChannel(std::string path, std::uint32_t timeout_ms) : path_(std::move(path)), timeout_ms_(timeout_ms) {}

    Exchange exchange(std::string_view request) override {
        sockaddr_un addr{};
        addr.sun_family = AF_UNIX;
        if (path_.empty() || path_.size() >= sizeof addr.sun_path) {
            return {};
        }
        std::memcpy(addr.sun_path, path_.data(), path_.size());
        const int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (fd < 0) {
            return {};
        }
        const Exchange result = talk(fd, addr, request);
        close(fd);
        return result;
    }

private:
    Exchange talk(int fd, const sockaddr_un& addr, std::string_view request) const {
        using Clock = std::chrono::steady_clock;
        const auto deadline = Clock::now() + std::chrono::milliseconds(timeout_ms_);
        const timeval limit{static_cast<time_t>(timeout_ms_ / 1000), static_cast<suseconds_t>((timeout_ms_ % 1000) * 1000)};
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof limit);  // also bounds connect on a local socket
        if (connect(fd, reinterpret_cast<const sockaddr*>(&addr), sizeof addr) != 0 ||
            send(fd, request.data(), request.size(), MSG_NOSIGNAL) != static_cast<ssize_t>(request.size())) {
            return {};
        }
        std::string reply;
        while (reply.size() <= kSupervisorLineMax) {
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
            pollfd p{fd, POLLIN, 0};
            if (left <= 0 || poll(&p, 1, static_cast<int>(left)) <= 0) {
                break;
            }
            char chunk[128];
            const ssize_t got = recv(fd, chunk, sizeof chunk, MSG_DONTWAIT);
            if (got <= 0) {
                break;
            }
            reply.append(chunk, static_cast<std::size_t>(got));
            const std::size_t end = reply.find('\n');
            if (end != std::string::npos) {
                return {Delivery::Answered, reply.substr(0, end)};
            }
        }
        return {Delivery::NoAnswer, {}};
    }

    std::string path_;
    std::uint32_t timeout_ms_;
};

}  // namespace synwave::hmi
