// =============================================================================
// SYNWAVE - main/update.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include "update.hpp"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <mutex>
#include <optional>
#include <vector>

#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/sha256.h"
#include "update_trust.hpp"

namespace synwave::hmi::update {

namespace {

constexpr const char* TAG = "update";
constexpr std::size_t kChunk = 4096;
constexpr std::uint64_t kDoorMs = 10 * 60 * 1000;
constexpr int kWrongCodes = 3;

std::mutex g_lock;  // guards g_status
Status g_status;
std::atomic<bool> g_github{false};
std::atomic<bool> g_package{false};
std::mutex g_work;  // one download or upload at a time: two would write the same partition
std::optional<Release> g_release;
const esp_partition_t* g_received = nullptr;  // a checked package waiting for a person
httpd_handle_t g_door = nullptr;
std::atomic<std::uint64_t> g_door_opened{0};
std::atomic<int> g_wrong{0};

std::uint64_t now_ms() { return static_cast<std::uint64_t>(esp_timer_get_time() / 1000); }

void set(Phase phase, const std::string& reason = "", const std::string& version = "") {
    const std::lock_guard<std::mutex> lock(g_lock);
    g_status.phase = phase;
    g_status.reason = reason;
    if (!version.empty()) {
        g_status.version = version;
    }
    g_status.percent = 0;
}

void percent(std::size_t done, std::size_t total) {
    const std::lock_guard<std::mutex> lock(g_lock);
    g_status.percent = total > 0 ? static_cast<int>(done * 100 / total) : 0;
}

struct Answer {
    std::string location;
};

esp_err_t on_header(esp_http_client_event_t* event) {
    auto* answer = static_cast<Answer*>(event->user_data);
    if (answer != nullptr && event->event_id == HTTP_EVENT_ON_HEADER && strcasecmp(event->header_key, "Location") == 0) {
        answer->location = event->header_value;
    }
    return ESP_OK;
}

// Opens an https address of GitHub, following at most three redirects to its own hosts. nullptr when it cannot.
esp_http_client_handle_t open(std::string url, std::int64_t& length) {
    for (int hop = 0; hop <= 3; ++hop) {
        Answer answer;
        esp_http_client_config_t config = {};
        config.url = url.c_str();
        config.timeout_ms = 15000;
        config.crt_bundle_attach = esp_crt_bundle_attach;
        config.disable_auto_redirect = true;
        config.buffer_size = 8192;
        config.buffer_size_tx = 4096;  // the signed address of a release file is long
        config.event_handler = on_header;
        config.user_data = &answer;
        esp_http_client_handle_t client = esp_http_client_init(&config);
        if (client == nullptr) {
            return nullptr;
        }
        esp_http_client_set_header(client, "User-Agent", "SYNWAVE-HMI");
        if (esp_http_client_open(client, 0) != ESP_OK) {
            esp_http_client_cleanup(client);
            return nullptr;
        }
        length = esp_http_client_fetch_headers(client);
        const int status = esp_http_client_get_status_code(client);
        esp_http_client_set_user_data(client, nullptr);
        if (status == 200) {
            return client;
        }
        esp_http_client_cleanup(client);
        if ((status != 301 && status != 302 && status != 307) || !redirect_allowed(answer.location)) {
            ESP_LOGW(TAG, "GitHub answered %d", status);
            return nullptr;
        }
        url = answer.location;
    }
    return nullptr;
}

std::string fetch_text(const std::string& url, std::size_t limit) {
    std::int64_t length = 0;
    esp_http_client_handle_t client = open(url, length);
    if (client == nullptr) {
        return {};
    }
    std::string text;
    char chunk[1024];
    int got = 0;
    while ((got = esp_http_client_read(client, chunk, sizeof chunk)) > 0 && text.size() < limit) {
        text.append(chunk, static_cast<std::size_t>(got));
    }
    if (got != 0 || !esp_http_client_is_complete_data_received(client)) {
        text.clear();
    }
    esp_http_client_cleanup(client);
    return text;
}

// An image that is refused must not be able to start: its header is erased. Never the partition that runs.
void spoil(const esp_partition_t* slot) {
    if (slot != esp_ota_get_running_partition()) {
        esp_partition_erase_range(slot, 0, slot->erase_size);
    }
}

// Writes `total` bytes given by `read` to the other partition and checks them. "" and the partition when it may start.
template <class Read>
std::string write_checked(std::size_t total, Read read, const std::string& version, const std::string& signature,
                          const std::string& published_sha, const esp_partition_t*& out) {
    const esp_partition_t* target = esp_ota_get_next_update_partition(nullptr);
    if (target == nullptr) {
        return "no_partition";
    }
    if (total == 0 || total > target->size || total > kMaxImage) {
        return "too_large";
    }
    esp_ota_handle_t handle = 0;
    if (esp_ota_begin(target, total, &handle) != ESP_OK) {
        return "flash";
    }
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
    std::vector<char> chunk(kChunk);
    std::size_t done = 0;
    std::string reason;
    while (done < total) {
        const int got = read(chunk.data(), std::min(kChunk, total - done));
        if (got <= 0) {
            reason = "cut";
            break;
        }
        if (esp_ota_write(handle, chunk.data(), static_cast<std::size_t>(got)) != ESP_OK) {
            reason = "flash";
            break;
        }
        mbedtls_sha256_update(&sha, reinterpret_cast<const unsigned char*>(chunk.data()), static_cast<std::size_t>(got));
        done += static_cast<std::size_t>(got);
        percent(done, total);
        vTaskDelay(1);  // the screen and the link go on while the flash is written
    }
    unsigned char digest[32];
    mbedtls_sha256_finish(&sha, digest);
    mbedtls_sha256_free(&sha);
    if (!reason.empty()) {
        esp_ota_abort(handle);
        spoil(target);
        return reason;
    }
    esp_app_desc_t description = {};
    if (esp_ota_end(handle) != ESP_OK || esp_ota_get_partition_description(target, &description) != ESP_OK) {
        spoil(target);
        return "image_invalid";
    }
    const std::string hash = to_hex(digest, sizeof digest);
    if (!published_sha.empty() && published_sha != hash) {
        spoil(target);
        return "bad_hash";
    }
    reason = refusal(description.project_name, description.version, version, esp_app_get_description()->version, hash,
                     signature);
    if (!reason.empty()) {
        spoil(target);
        return reason;
    }
    out = target;
    return "";
}

void start_it(const esp_partition_t* target) {
    if (esp_ota_set_boot_partition(target) != ESP_OK) {
        set(Phase::Failed, "ota_boot");
        return;
    }
    ESP_LOGI(TAG, "restarting into the new version");
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
}

std::string header(httpd_req_t* request, const char* name, std::size_t limit) {
    const std::size_t size = httpd_req_get_hdr_value_len(request, name);
    if (size == 0 || size > limit) {
        return {};
    }
    std::string value(size + 1, '\0');
    if (httpd_req_get_hdr_value_str(request, name, value.data(), value.size()) != ESP_OK) {
        return {};
    }
    value.resize(size);
    return value;
}

esp_err_t reply(httpd_req_t* request, const char* status, const std::string& text) {
    httpd_resp_set_status(request, status);
    httpd_resp_set_type(request, "text/plain");
    httpd_resp_set_hdr(request, "Connection", "close");
    return httpd_resp_send(request, text.c_str(), HTTPD_RESP_USE_STRLEN);
}

// POST /update: the image as the body, its name, its signature and the code of the screen in headers.
esp_err_t take_package(httpd_req_t* request) {
    const Status now = status();
    if (!g_package || now.phase != Phase::Waiting || g_wrong >= kWrongCodes) {
        reply(request, "403 Forbidden", "closed\n");
        return ESP_FAIL;
    }
    if (header(request, "X-Synwave-Code", 6) != now.code) {
        ++g_wrong;
        reply(request, "403 Forbidden", "wrong code\n");
        return ESP_FAIL;
    }
    const std::optional<std::string> version = version_of_name(header(request, "X-Synwave-File", 80));
    const std::string signature = header(request, "X-Synwave-Signature", 128);
    if (!version || signature.size() != 128) {
        reply(request, "400 Bad Request", "bad_name or bad_signature\n");
        return ESP_FAIL;
    }
    const std::unique_lock<std::mutex> work(g_work, std::try_to_lock);
    if (!work.owns_lock()) {
        reply(request, "409 Conflict", "busy\n");
        return ESP_FAIL;
    }
    set(Phase::Downloading, "", *version);
    const esp_partition_t* target = nullptr;
    int timeouts = 0;
    const std::string reason = write_checked(
        request->content_len,
        [request, &timeouts](char* data, std::size_t size) {
            int got = 0;
            do {
                got = httpd_req_recv(request, data, size);
            } while (got == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 6);
            return got;
        },
        *version, signature, "", target);
    if (!reason.empty()) {
        set(Phase::Failed, reason);
        reply(request, "400 Bad Request", reason + "\n");
        return ESP_FAIL;
    }
    g_received = target;
    set(Phase::Ready);
    return reply(request, "200 OK", "received and checked: install it on the screen\n");
}

void close_door() {
    if (g_door != nullptr) {
        httpd_stop(g_door);
        g_door = nullptr;
    }
}

}  // namespace

Status status() {
    const std::lock_guard<std::mutex> lock(g_lock);
    return g_status;
}

void switches(bool github, bool package) {
    g_github = github;
    g_package = package;
}

void check() {
    const std::unique_lock<std::mutex> work(g_work, std::try_to_lock);
    if (!work.owns_lock() || !g_github) {
        return;
    }
    set(Phase::Checking);
    g_release.reset();
    g_received = nullptr;
    const std::string body = fetch_text("https://api.github.com/repos/" + std::string(kRepository) + "/releases/latest", 96 * 1024);
    if (body.empty()) {
        set(Phase::Failed, "github_unreachable");
        return;
    }
    std::string why;
    const std::optional<Release> release = parse_release(body, why);
    if (!release) {
        set(Phase::Failed, why);
    } else if (!newer(release->version, esp_app_get_description()->version)) {
        set(Phase::UpToDate);
    } else {
        g_release = release;
        set(Phase::Available, "", release->version);
    }
}

void install() {
    const std::unique_lock<std::mutex> work(g_work, std::try_to_lock);
    if (!work.owns_lock()) {
        return;
    }
    const Phase phase = status().phase;
    if (phase == Phase::Ready && g_received != nullptr && g_package) {
        start_it(g_received);
        return;
    }
    if (phase != Phase::Available || !g_release || !g_github) {
        return;
    }
    const Release release = *g_release;
    set(Phase::Downloading);
    const std::string sha = first_word(fetch_text(release.sha_url, 512));
    const std::string signature = first_word(fetch_text(release.signature_url, 512));
    std::int64_t length = 0;
    esp_http_client_handle_t client = sha.empty() || signature.empty() ? nullptr : open(release.image_url, length);
    if (client == nullptr || length <= 0) {
        if (client != nullptr) {
            esp_http_client_cleanup(client);
        }
        set(Phase::Failed, "github_unreachable");
        return;
    }
    const esp_partition_t* target = nullptr;
    const std::string reason = write_checked(
        static_cast<std::size_t>(length),
        [client](char* data, std::size_t size) { return esp_http_client_read(client, data, static_cast<int>(size)); },
        release.version, signature, sha, target);
    esp_http_client_cleanup(client);
    if (!reason.empty()) {
        set(Phase::Failed, reason);
        return;
    }
    start_it(target);
}

void receive(bool wanted) {
    if (!wanted || !g_package) {
        close_door();
        if (status().phase == Phase::Waiting) {
            set(Phase::Idle);
        }
        return;
    }
    close_door();
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 8480;
    config.ctrl_port = 32780;
    config.stack_size = 10240;
    config.max_open_sockets = 2;
    config.recv_wait_timeout = 10;
    if (httpd_start(&g_door, &config) != ESP_OK) {
        g_door = nullptr;
        set(Phase::Failed, "no_port");
        return;
    }
    httpd_uri_t route = {};
    route.uri = "/update";
    route.method = HTTP_POST;
    route.handler = take_package;
    httpd_register_uri_handler(g_door, &route);
    char code[8];
    std::snprintf(code, sizeof code, "%06u", static_cast<unsigned>(esp_random() % 1000000u));
    g_wrong = 0;
    g_received = nullptr;
    g_release.reset();
    g_door_opened = now_ms();
    const std::lock_guard<std::mutex> lock(g_lock);
    g_status = Status{};
    g_status.phase = Phase::Waiting;
    g_status.code = code;
}

void tick() {
    if (g_door != nullptr && (!g_package || now_ms() - g_door_opened > kDoorMs) && status().phase != Phase::Downloading) {
        receive(false);
    }
}

void confirm_running() {
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
        state == ESP_OTA_IMG_PENDING_VERIFY) {
        esp_ota_mark_app_valid_cancel_rollback();
        ESP_LOGI(TAG, "the running version is accepted");
    }
}

}  // namespace synwave::hmi::update
