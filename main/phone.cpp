// =============================================================================
// SYNWAVE - main/phone.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include "phone.hpp"

#include <atomic>
#include <string>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "nvs.h"

namespace synwave::hmi::phone {

namespace {

const char* const TAG = "phone";
constexpr int kPhones = 2;  // at once: the sockets of the display are few

std::atomic<bool> g_enabled{false};
PhoneRelay* g_relay = nullptr;

struct Client {
    int socket = -1;
    std::uint32_t number = 0;
};

void drop(Client& client) {
    if (client.socket >= 0) {
        close(client.socket);
        g_relay->disconnected(client.number);
        client = Client();
    }
}

int listen_on_port() {
    const int server = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (server < 0) {
        return -1;
    }
    const int yes = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(kPhonePort);
    if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof address) != 0 || listen(server, kPhones) != 0) {
        close(server);
        return -1;
    }
    return server;
}

void accept_one(int server, Client (&clients)[kPhones]) {
    const int got = accept(server, nullptr, nullptr);
    if (got < 0) {
        return;
    }
    for (Client& client : clients) {
        if (client.socket < 0) {
            const std::uint32_t number = g_relay->connected();
            if (number == 0) {
                break;
            }
            const timeval limit = {2, 0};
            setsockopt(got, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof limit);
            client = {got, number};
            return;
        }
    }
    close(got);
}

bool send_all(int socket, const std::string& bytes) {
    std::size_t sent = 0;
    while (sent < bytes.size()) {
        const int n = send(socket, bytes.data() + sent, bytes.size() - sent, 0);
        if (n <= 0) {
            return false;
        }
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

void run(void*) {
    int server = -1;
    Client clients[kPhones];
    static char chunk[kPhoneChunk];
    for (;;) {
        const bool want = g_enabled && g_relay->offered();
        if (!want) {
            for (Client& client : clients) {
                drop(client);
            }
            if (server >= 0) {
                close(server);
                server = -1;
            }
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }
        if (server < 0) {
            server = listen_on_port();
            if (server < 0) {
                ESP_LOGW(TAG, "cannot listen on port %u", static_cast<unsigned>(kPhonePort));
                vTaskDelay(pdMS_TO_TICKS(2000));
                continue;
            }
        }
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(server, &readable);
        int highest = server;
        const bool room = g_relay->room();
        for (const Client& client : clients) {
            if (client.socket >= 0 && room) {
                FD_SET(client.socket, &readable);
                highest = client.socket > highest ? client.socket : highest;
            }
        }
        timeval wait = {0, 30000};
        const int ready = select(highest + 1, &readable, nullptr, nullptr, &wait);
        if (ready > 0 && FD_ISSET(server, &readable)) {
            accept_one(server, clients);
        }
        for (Client& client : clients) {
            if (client.socket < 0) {
                continue;
            }
            if (ready > 0 && FD_ISSET(client.socket, &readable)) {
                const int got = recv(client.socket, chunk, sizeof chunk, 0);
                if (got <= 0) {
                    drop(client);
                    continue;
                }
                g_relay->from_phone(client.number, std::string_view(chunk, static_cast<std::size_t>(got)));
            }
            const std::string out = g_relay->for_phone(client.number);
            if ((!out.empty() && !send_all(client.socket, out)) || g_relay->ended(client.number)) {
                drop(client);
            }
        }
    }
}

}  // namespace

void start(PhoneRelay& relay) {
    g_relay = &relay;
    nvs_handle_t handle;
    if (nvs_open("phone", NVS_READONLY, &handle) == ESP_OK) {
        std::uint8_t on = 0;
        if (nvs_get_u8(handle, "on", &on) == ESP_OK) {
            g_enabled = on == 1;
        }
        nvs_close(handle);
    }
    xTaskCreate(run, "phone", 6144, nullptr, 3, nullptr);
}

bool enabled() { return g_enabled; }

void set_enabled(bool on) {
    g_enabled = on;
    nvs_handle_t handle;
    if (nvs_open("phone", NVS_READWRITE, &handle) != ESP_OK) {
        ESP_LOGW(TAG, "the switch of the phones could not be saved");
        return;
    }
    if (nvs_set_u8(handle, "on", on ? 1 : 0) != ESP_OK || nvs_commit(handle) != ESP_OK) {
        ESP_LOGW(TAG, "the switch of the phones could not be saved");
    }
    nvs_close(handle);
}

}  // namespace synwave::hmi::phone
