// =============================================================================
// SYNWAVE - tests/test_supervisor_socket.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The Linux supervisor channel against a simulated supervisor on a real local socket.
#include "supervisor_sim.hpp"
#include "supervisor_socket_linux.hpp"

#include <cstdio>
#include <string>
#include <thread>

#define CHECK(condition) do { if (!(condition)) { std::printf("FAIL line %d\n", __LINE__); return 1; } } while (false)

using namespace synwave::hmi;

namespace {

// Accepts one connection, reads the request and answers as the simulated supervisor; a silent one waits for the close.
void serve(int listener, SimulatedSupervisor& sim) {
    const int fd = accept(listener, nullptr, nullptr);
    if (fd < 0) {
        return;
    }
    char chunk[256];
    const ssize_t got = recv(fd, chunk, sizeof chunk, 0);
    if (got > 0) {
        const std::string reply = sim.handle(std::string_view(chunk, static_cast<std::size_t>(got)));
        if (reply.empty()) {
            while (recv(fd, chunk, sizeof chunk, 0) > 0) {
            }
        } else {
            send(fd, reply.data(), reply.size(), MSG_NOSIGNAL);
        }
    }
    close(fd);
}

}  // namespace

int main() {
    const std::string path = "/tmp/synwave-sup-" + std::to_string(getpid()) + ".sock";
    UnixSocketChannel channel(path, 300);
    ChannelSupervisor supervisor(channel);
    CHECK(supervisor.mute().status == "failed");  // nobody listens

    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    path.copy(addr.sun_path, sizeof addr.sun_path - 1);
    const int listener = socket(AF_UNIX, SOCK_STREAM, 0);
    CHECK(listener >= 0 && bind(listener, reinterpret_cast<const sockaddr*>(&addr), sizeof addr) == 0 && listen(listener, 4) == 0);

    SimulatedSupervisor sim;
    std::thread server([&] { serve(listener, sim); });
    const MuteOutcome done = supervisor.mute();
    server.join();
    CHECK(done.status == "completed" && sim.muted);

    sim.mode = SimulatedSupervisor::Mode::Silent;
    server = std::thread([&] { serve(listener, sim); });
    const MuteOutcome unknown = supervisor.mute();
    server.join();
    CHECK(unknown.status.empty() && sim.requests == 2);

    close(listener);
    unlink(path.c_str());
    std::puts("supervisor socket ok");
    return 0;
}
