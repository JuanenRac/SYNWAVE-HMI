// =============================================================================
// SYNWAVE - tests/test_settings_file.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The settings file of the microSD card: what goes into it, what a file may change and what is refused, the cryptography
// against published values and how the file is written.
#include <cstdint>
#include <cstdio>
#include <string>

#include "settings_file.hpp"

namespace {

using namespace synwave::hmi;

int g_failures = 0;

#define CHECK(x)                                            \
    do {                                                    \
        if (!(x)) {                                         \
            std::printf("line %d: %s\n", __LINE__, #x);     \
            ++g_failures;                                   \
        }                                                   \
    } while (false)

const std::uint8_t kSalt[card::kSaltBytes] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
const std::uint8_t kNonce[cardcrypto::kNonceBytes] = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1, 2};
const char* const kPhrase = "a long enough phrase";

Settings some() {
    Settings s;
    s.language = 1;
    s.theme = 1;
    s.brightness = 55;
    s.wifi_ssid = "studio \"north\"";
    s.wifi_password = "wifi-secret-123";
    s.server_url = "https://synwave.local:8443";
    s.token = "token-secret-456";
    s.cert_sha256 = std::string(64, 'a');
    s.live_meters = false;
    return s;
}

std::string file_of(const Settings& s, const std::string& phrase = {}) {
    return card::export_text(s, phrase, kSalt, kNonce, card::kLeastIterations);
}

std::string replaced(std::string text, const std::string& from, const std::string& to) {
    const std::size_t at = text.find(from);
    CHECK(at != std::string::npos);
    if (at != std::string::npos) {
        text.replace(at, from.size(), to);
    }
    return text;
}

void cryptography() {
    // SHA-256("abc"), and PBKDF2-HMAC-SHA256("password", "salt", 2): published values
    CHECK(cardcrypto::to_hex(cardcrypto::sha256("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const std::uint8_t salt[4] = {'s', 'a', 'l', 't'};
    CHECK(cardcrypto::to_hex(cardcrypto::pbkdf2_block("password", salt, sizeof salt, 2)) == "ae4d0c95af6b46d32d0adff928f06dd02a303f8ef3c251dfd6e2d85a95474c43");
    cardcrypto::Key key{};
    for (std::size_t i = 0; i < key.size(); ++i) {
        key[i] = static_cast<std::uint8_t>(0x80 + i);
    }
    const std::uint8_t nonce[cardcrypto::kNonceBytes] = {0x07, 0, 0, 0, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47};
    // the key and nonce of the AEAD example of RFC 8439, section 2.8.2
    const std::string aad("\x50\x51\x52\x53\xc0\xc1\xc2\xc3\xc4\xc5\xc6\xc7", 12);
    const std::string plain = "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.";
    const std::string sealed = cardcrypto::encrypt(key, nonce, aad, plain);
    CHECK(sealed.size() == plain.size() + 16);
    CHECK(cardcrypto::to_hex(reinterpret_cast<const std::uint8_t*>(sealed.data()) + plain.size(), 16) == "1ae10b594f09e26a7e902ecbd0600691");
    std::string back;
    CHECK(cardcrypto::decrypt(key, nonce, aad, sealed, back) && back == plain);
    CHECK(!cardcrypto::decrypt(key, nonce, "other", sealed, back) && back.empty());
}

void without_passphrase() {
    const Settings from = some();
    const std::string text = file_of(from);
    CHECK(text.find("wifi-secret") == std::string::npos);
    CHECK(text.find("token-secret") == std::string::npos);
    CHECK(text.find(from.cert_sha256) == std::string::npos);
    CHECK(text.find("secrets") == std::string::npos);
    CHECK(text.find("card") == std::string::npos);

    // the same settings change nothing
    CHECK(card::load(from, text, "").why == card::Why::Unchanged);

    const Settings now;
    const card::Loaded got = card::load(now, text, "");
    CHECK(got.why == card::Why::None);
    CHECK(got.next.language == 1 && got.next.brightness == 55 && got.next.wifi_ssid == from.wifi_ssid);
    CHECK(got.next.server_url == from.server_url && got.next.token.empty() && got.next.wifi_password.empty());
    CHECK(got.pair_again && got.next.cert_sha256.empty());
    CHECK(!got.changes.empty());
}

void secrets_stay_at_home() {
    // another network and another server without their secrets: the stored ones are not sent there
    Settings now = some();
    Settings other = some();
    other.wifi_ssid = "somewhere else";
    other.server_url = "https://other.local";
    const card::Loaded got = card::load(now, file_of(other), "");
    CHECK(got.why == card::Why::None);
    CHECK(got.next.wifi_password.empty() && got.next.token.empty() && got.next.cert_sha256.empty());
    CHECK(got.wifi_password == card::Secret::Forgotten && got.token == card::Secret::Forgotten);
    // the same server and network keep them
    other = some();
    other.brightness = 90;
    const card::Loaded same = card::load(now, file_of(other), "");
    CHECK(same.next.wifi_password == now.wifi_password && same.next.token == now.token && same.next.cert_sha256 == now.cert_sha256);
    CHECK(same.changes.size() == 1 && same.changes[0].key == card::Key::Brightness);
}

void with_passphrase() {
    const Settings from = some();
    const std::string text = file_of(from, kPhrase);
    CHECK(text.find("wifi-secret") == std::string::npos);
    CHECK(text.find("token-secret") == std::string::npos);
    CHECK(text.find(kPhrase) == std::string::npos);
    CHECK(file_of(from, "short").empty());

    const Settings now;
    CHECK(card::load(now, text, "").why == card::Why::NeedsPassphrase);
    CHECK(card::load(now, text, "another long phrase").why == card::Why::WrongPassphrase);
    const card::Loaded got = card::load(now, text, kPhrase);
    CHECK(got.why == card::Why::None && got.has_secrets);
    CHECK(got.next.wifi_password == from.wifi_password && got.next.token == from.token);
    CHECK(got.wifi_password == card::Secret::Taken && got.token == card::Secret::Taken);
    // a changed secret is not taken
    const std::size_t at = text.find("\"data\":\"") + 8;
    std::string broken = text;
    broken[at] = broken[at] == '0' ? '1' : '0';
    CHECK(card::load(now, broken, kPhrase).why == card::Why::WrongPassphrase);
    // the secrets of one file do not fit the settings of another
    Settings other = from;
    other.server_url = "https://evil.local";
    const std::string theirs = file_of(other);
    const std::string mixed = theirs.substr(0, theirs.size() - 1) + text.substr(text.find(",\"secrets\":"));
    CHECK(card::load(now, mixed, kPhrase).why == card::Why::WrongPassphrase);
}

void protections() {
    // a file never opens what is closed here, and may close what is open
    Settings from = some();
    from.allow_plain_http = from.update_github = from.update_package = from.ews_screen = true;
    Settings now;
    now.edit_rds = false;
    const card::Loaded got = card::load(now, file_of(from), "");
    CHECK(got.why == card::Why::None);
    CHECK(!got.next.allow_plain_http && !got.next.update_github && !got.next.update_package && !got.next.ews_screen && !got.next.edit_rds);
    CHECK(got.kept.size() == 5);
    Settings closing;
    closing.edit_level = false;
    Settings open = from;
    const card::Loaded closed = card::load(open, file_of(closing), "");
    CHECK(!closed.next.ews_screen && !closed.next.update_github && !closed.next.edit_level);
    // the card switches and the setup steps are never moved
    Settings keep = some();
    keep.card_enabled = keep.card_passwords = keep.setup_offered = true;
    const card::Loaded kept = card::load(keep, file_of(Settings{}), "");
    CHECK(kept.next.card_enabled && kept.next.card_passwords && kept.next.setup_offered);
}

void refusals() {
    const Settings now;
    const Settings from = some();
    const std::string text = file_of(from);
    const auto why = [&now](const std::string& file) {
        const card::Loaded got = card::load(now, file, "");
        if (got.why != card::Why::None && got.why != card::Why::Unchanged) {
            // a refused file changes nothing
            CHECK(card::same_settings(got.next, now) && got.changes.empty());
        }
        return got.why;
    };
    CHECK(why("") == card::Why::Invalid);
    CHECK(why("not json") == card::Why::Invalid);
    CHECK(why("{}") == card::Why::Invalid);
    CHECK(why(text.substr(0, text.size() / 2)) == card::Why::Invalid);
    CHECK(why(text + "x") == card::Why::Invalid);
    CHECK(why(std::string(card::kMaxFile + 1, ' ') + text) == card::Why::Invalid);
    CHECK(why(replaced(text, "synwave-hmi-settings", "nexuswave-hmi-settings")) == card::Why::Family);
    CHECK(why(replaced(text, "\"version\":1", "\"version\":2")) == card::Why::Version);
    CHECK(why(replaced(text, "\"brightness\":55", "\"brightness\":56")) == card::Why::Damaged);
    CHECK(why(replaced(text, "\"brightness\":55", "\"brightness\":5000")) == card::Why::Invalid);
    CHECK(why(replaced(text, "\"brightness\":55", "\"brightness\":\"55\"")) == card::Why::Invalid);
    CHECK(why(replaced(text, "\"menu_all\":false", "\"unknown\":false")) == card::Why::Invalid);
    CHECK(why(replaced(text, ",\"menu_all\":false", "")) == card::Why::Invalid);
    Settings bad = from;
    bad.server_url = "http://example.com";
    CHECK(why(file_of(bad)) == card::Why::Invalid);
    bad.server_url = "ftp://x";
    CHECK(why(file_of(bad)) == card::Why::Invalid);
}

std::string slurp(const std::string& path) {
    std::string out;
    return card::detail::read_one(path, out) == card::Read::Ok ? out : std::string("<none>");
}

void writing() {
    const std::string path = "test_settings_file.json";
    const auto clean = [&path] {
        for (const char* end : {"", ".tmp", ".bak"}) {
            std::remove((path + end).c_str());
        }
    };
    clean();
    std::string out;
    CHECK(card::read_file(path, out) == card::Read::NoFile);
    CHECK(card::write_file(path, "first"));
    CHECK(card::write_file(path, "second"));
    CHECK(card::read_file(path, out) == card::Read::Ok && out == "second");
    CHECK(slurp(path + ".tmp") == "<none>" && slurp(path + ".bak") == "<none>");
    // cut between the two renames: the old text is in .bak
    CHECK(std::rename(path.c_str(), (path + ".bak").c_str()) == 0);
    CHECK(card::read_file(path, out) == card::Read::Ok && out == "second");
    CHECK(card::write_file(path, "third"));
    CHECK(card::read_file(path, out) == card::Read::Ok && out == "third");
    // too big: nothing is touched
    CHECK(!card::write_file(path, std::string(card::kMaxFile + 1, 'x')));
    CHECK(card::read_file(path, out) == card::Read::Ok && out == "third");
    CHECK(!card::write_file("no-such-folder/settings.json", "x"));
    clean();
}

// no answer, a format that is not read, a card that fails: each is said apart
void mount_faults() {
    CHECK(card::mount_fault(0x107) == card::MountFault::NoCard && card::mount_fault(0x105) == card::MountFault::NoCard);
    CHECK(card::mount_fault(-1) == card::MountFault::Format);
    CHECK(card::mount_fault(0x109) == card::MountFault::Unreadable);
}

}  // namespace

int main() {
    mount_faults();
    cryptography();
    without_passphrase();
    secrets_stay_at_home();
    with_passphrase();
    protections();
    refusals();
    writing();
    std::printf(g_failures == 0 ? "PASS\n" : "FAIL (%d)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
