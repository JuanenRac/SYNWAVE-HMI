// =============================================================================
// SYNWAVE - core/link/main_linux.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// synwave-hmi-link on Linux: the serial port of the display and the server of this computer. Draft, not yet run
// against a display or a compute module.
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "outputs.hpp"
#include "link_config.hpp"
#include "link_service.hpp"
#include "server_client.hpp"
#include "server_state.hpp"
#include "supervisor_socket_linux.hpp"

namespace {

using namespace synwave::hmi;

volatile std::sig_atomic_t g_stop = 0;
void on_signal(int) { g_stop = 1; }

std::uint64_t now_ms() {
    using namespace std::chrono;
    return static_cast<std::uint64_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

std::string read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// Body of a GET with status 200, or empty. HTTP/1.0 so that the answer is not sent in chunks.
std::string http_get(const LinkConfig& cfg, const std::string& token, const char* path) {
    constexpr std::size_t kMaxAnswer = 256 * 1024;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(cfg.server_port);
    if (inet_pton(AF_INET, cfg.server_address.c_str(), &addr.sin_addr) != 1) {
        return {};
    }
    const int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return {};
    }
    timeval limit{1, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof limit);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof limit);
    std::string answer;
    const std::string request = std::string("GET ") + path + " HTTP/1.0\r\nHost: localhost\r\nAuthorization: Bearer " + token + "\r\n\r\n";
    if (connect(fd, reinterpret_cast<const sockaddr*>(&addr), sizeof addr) == 0 &&
        send(fd, request.data(), request.size(), MSG_NOSIGNAL) == static_cast<ssize_t>(request.size())) {
        char chunk[4096];
        ssize_t got = 0;
        const std::uint64_t deadline = now_ms() + 2000;
        while ((got = recv(fd, chunk, sizeof chunk, 0)) > 0 && answer.size() < kMaxAnswer && now_ms() < deadline) {
            answer.append(chunk, static_cast<std::size_t>(got));
        }
        if (got != 0) {
            answer.clear();  // cut, too slow or too long
        }
    }
    close(fd);
    const std::size_t body = answer.find("\r\n\r\n");
    if (body == std::string::npos || answer.size() < 12 || answer.compare(9, 3, "200") != 0) {
        return {};
    }
    return answer.substr(body + 4);
}

// The server is read in its own thread: a slow answer never delays a mute.
class ServerSource final : public StateSource, public ListSource {
public:
    explicit ServerSource(const LinkConfig& cfg) : cfg_(cfg), thread_([this] { run(); }) {}
    ~ServerSource() override {
        stop_ = true;
        thread_.join();
    }
    ServerSource(const ServerSource&) = delete;
    ServerSource& operator=(const ServerSource&) = delete;

    StateReport latest(std::uint64_t now) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        return cache_.get(std::max(now, set_ms_));
    }

    void want(ListKind kind) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (kind != wanted_) {
            wanted_ = kind;
            list_body_.clear();
        }
    }

    std::optional<std::string> body(ListKind kind, std::uint64_t now) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (kind != wanted_ || list_body_.empty() || now > list_ms_ + 2 * cfg_.poll_ms + 1000) {
            return std::nullopt;
        }
        return list_body_;
    }

private:
    void run() {
        while (!stop_) {
            std::string token = read_file(cfg_.token_file);
            while (!token.empty() && (token.back() == '\n' || token.back() == '\r' || token.back() == ' ')) {
                token.pop_back();
            }
            StateReport report;
            const std::uint64_t asked = now_ms();
            if (!token.empty() && token.find_first_of("\r\n ") == std::string::npos) {
                report = report_from_server(http_get(cfg_, token, "/api/v1/system"), http_get(cfg_, token, "/api/v1/telemetry"),
                                            http_get(cfg_, token, "/api/v1/alarms"));
                // so that the screen can offer its setup assistant; a server that does not say it leaves it closed
                report.commissioned = parse_panel_info(http_get(cfg_, token, "/api/auth/panel")).commissioned;
                // which pages the screen leaves out; without an answer it is not said and every page is offered
                report.modes = modes_of(parse_outputs(http_get(cfg_, token, "/api/v1/outputs")));
                // of the factory; a server without the route answers 404 and everything stays available
                report.equipment = parse_equipment(http_get(cfg_, token, "/api/v1/equipment"));
            }
            {
                const std::lock_guard<std::mutex> lock(mutex_);
                cache_.set(report, asked);  // the age counts from before the question
                set_ms_ = asked;
            }
            const ListKind kind = wanted();
            if (kind != ListKind::None && !token.empty() && token.find_first_of("\r\n ") == std::string::npos) {
                const std::uint64_t list_asked = now_ms();
                std::string list = http_get(cfg_, token, path_of(kind));
                const std::lock_guard<std::mutex> lock(mutex_);
                if (kind == wanted_) {
                    list_body_ = std::move(list);
                    list_ms_ = list_asked;
                }
            }
            // a list the screen has just asked for is not left waiting for the next reading
            for (std::uint32_t waited = 0; waited < cfg_.poll_ms && !stop_ && wanted() == kind; waited += 100) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
    }

    ListKind wanted() {
        const std::lock_guard<std::mutex> lock(mutex_);
        return wanted_;
    }

    const LinkConfig cfg_;
    std::mutex mutex_;
    ListKind wanted_ = ListKind::None;
    std::string list_body_;
    std::uint64_t list_ms_ = 0;
    CachedSource cache_;
    std::uint64_t set_ms_ = 0;
    std::atomic<bool> stop_{false};
    std::thread thread_;  // last member: it starts when the others exist
};

// Opens once, exclusive, without hang-up on close so that closing does not move DTR and RTS (they reset the display).
int open_port(const std::string& path) {
    const int fd = open(path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        return -1;
    }
    termios tio{};
    if (ioctl(fd, TIOCEXCL) != 0 || tcgetattr(fd, &tio) != 0) {
        close(fd);
        return -1;
    }
    cfmakeraw(&tio);
    tio.c_cflag |= CLOCAL | CREAD;
    tio.c_cflag &= ~static_cast<tcflag_t>(HUPCL);
    if (tcsetattr(fd, TCSANOW, &tio) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

bool write_all(int fd, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        const ssize_t n = write(fd, data.data() + sent, data.size() - sent);
        if (n > 0) {
            sent += static_cast<std::size_t>(n);
            continue;
        }
        pollfd p{fd, POLLOUT, 0};
        if ((n < 0 && errno != EAGAIN && errno != EINTR) || poll(&p, 1, 100) <= 0) {
            return false;
        }
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fputs("usage: synwave-hmi-link <configuration file>\n", stderr);
        return 2;
    }
    const std::string text = read_file(argv[1]);
    if (text.empty()) {
        std::fputs("synwave-hmi-link: cannot read the configuration file\n", stderr);
        return 2;
    }
    const LinkConfigResult parsed = parse_link_config(text);
    if (parsed.rejected != 0) {
        std::fprintf(stderr, "synwave-hmi-link: %u configuration lines rejected\n", parsed.rejected);
        return 2;
    }
    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);

    ServerSource source(parsed.config);
    UnixSocketChannel channel(parsed.config.supervisor_socket, parsed.config.supervisor_timeout_ms);
    std::unique_ptr<Supervisor> supervisor;
    if (parsed.config.supervisor_socket.empty()) {
        supervisor = std::make_unique<NoSupervisor>();
    } else {
        supervisor = std::make_unique<ChannelSupervisor>(channel);
    }
    LinkService service(source, *supervisor, &source);
    if (parsed.config.send_settings) {
        service.give_settings(parsed.config.panel);
    }
    std::string said_leds;
    bool said_refused = false;
    int fd = -1;
    std::uint64_t retry_ms = 1000;  // 1 to 30 s, growing while the display does not answer
    while (g_stop == 0) {
        if (fd < 0) {
            fd = open_port(parsed.config.port);
            if (fd >= 0) {
                service.reset(now_ms());
            }
        }
        if (fd >= 0) {
            pollfd p{fd, POLLIN, 0};
            const int ready = poll(&p, 1, 50);
            bool alive = !(ready > 0 && (p.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0);
            char chunk[4096];
            if (alive && ready > 0 && (p.revents & POLLIN) != 0) {
                const ssize_t n = read(fd, chunk, sizeof chunk);
                if (n > 0) {
                    alive = write_all(fd, service.receive(std::string_view(chunk, static_cast<std::size_t>(n)), now_ms()));
                } else if (n == 0 || (errno != EAGAIN && errno != EINTR)) {
                    alive = false;
                }
            }
            if (alive) {
                alive = write_all(fd, service.tick(now_ms()));
            }
            if (service.linked(now_ms())) {
                retry_ms = 1000;
            }
            if (service.settings_refused() != said_refused) {
                said_refused = service.settings_refused();
                if (said_refused) {
                    std::fputs("synwave-hmi-link: the display refused the settings\n", stderr);
                }
            }
            // the journal keeps what the front LEDs show, only when it changes
            if (const std::optional<LedReport>& leds = service.leds()) {
                const std::string now_shown = leds->driver ? leds->color + " brightness " + std::to_string(leds->brightness) : "no LED driver";
                if (now_shown != said_leds) {
                    said_leds = now_shown;
                    std::fprintf(stderr, "synwave-hmi-link: front LEDs: %s\n", now_shown.c_str());
                }
            }
            // A silent display: open the port again, each time after a longer wait.
            if (alive && !service.silent(now_ms())) {
                continue;
            }
            close(fd);
            fd = -1;
        }
        for (std::uint64_t waited = 0; waited < retry_ms && g_stop == 0; waited += 100) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        retry_ms = std::min<std::uint64_t>(retry_ms * 2, 30000);
    }
    if (fd >= 0) {
        close(fd);
    }
    return 0;
}
