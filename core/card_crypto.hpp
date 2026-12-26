// SYNWAVE-HMI - core/card_crypto.hpp: the cryptography of the settings file on the microSD card: SHA-256, HMAC-SHA256, PBKDF2 (one block of 32 bytes)
// and ChaCha20-Poly1305. The same code as the settings file of the panels of A.R.M.O.R. of the same author. Pure: tested on a computer against known values.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace synwave::hmi::cardcrypto {

using Digest = std::array<std::uint8_t, 32>;

class Sha256 {
 public:
  Sha256() { reset(); }
  void reset() {
    state_ = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au, 0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    length_ = 0;
    used_ = 0;
  }
  void update(const std::uint8_t* data, std::size_t size) {
    length_ += size;
    while (size > 0) {
      const std::size_t take = std::min<std::size_t>(size, block_.size() - used_);
      for (std::size_t i = 0; i < take; ++i) block_[used_ + i] = data[i];
      used_ += take; data += take; size -= take;
      if (used_ == block_.size()) { compress(); used_ = 0; }
    }
  }
  void update(std::string_view text) { update(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()); }
  Digest finish() {
    const std::uint64_t bits = static_cast<std::uint64_t>(length_) * 8u;
    const std::uint8_t one = 0x80, zero = 0;
    update(&one, 1);
    while (used_ != 56) update(&zero, 1);
    std::uint8_t tail[8];
    for (int i = 0; i < 8; ++i) tail[i] = static_cast<std::uint8_t>(bits >> (56 - 8 * i));
    update(tail, 8);
    Digest out{};
    for (std::size_t i = 0; i < 8; ++i) for (int j = 0; j < 4; ++j) out[i * 4 + static_cast<std::size_t>(j)] = static_cast<std::uint8_t>(state_[i] >> (24 - 8 * j));
    reset();
    return out;
  }

 private:
  static std::uint32_t rotr(std::uint32_t x, unsigned n) { return (x >> n) | (x << (32 - n)); }
  void compress() {
    static constexpr std::uint32_t k[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau, 0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
    std::uint32_t w[64];
    for (std::size_t i = 0; i < 16; ++i) w[i] = (static_cast<std::uint32_t>(block_[i * 4]) << 24) | (static_cast<std::uint32_t>(block_[i * 4 + 1]) << 16) | (static_cast<std::uint32_t>(block_[i * 4 + 2]) << 8) | block_[i * 4 + 3];
    for (std::size_t i = 16; i < 64; ++i) {
      const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3), s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    std::uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3], e = state_[4], f = state_[5], g = state_[6], h = state_[7];
    for (std::size_t i = 0; i < 64; ++i) {
      const std::uint32_t t1 = h + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
      const std::uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    state_[0] += a; state_[1] += b; state_[2] += c; state_[3] += d; state_[4] += e; state_[5] += f; state_[6] += g; state_[7] += h;
  }
  std::array<std::uint32_t, 8> state_{};
  std::array<std::uint8_t, 64> block_{};
  std::size_t used_ = 0;
  std::uint64_t length_ = 0;
};

inline Digest sha256(std::string_view text) {
  Sha256 hash;
  hash.update(text);
  return hash.finish();
}

inline Digest hmac_sha256(const std::uint8_t* key, std::size_t key_size, std::string_view message) {
  std::array<std::uint8_t, 64> pad{};
  if (key_size > pad.size()) {
    Sha256 shrink;
    shrink.update(key, key_size);
    const Digest shrunk = shrink.finish();
    for (std::size_t i = 0; i < shrunk.size(); ++i) pad[i] = shrunk[i];
  } else {
    for (std::size_t i = 0; i < key_size; ++i) pad[i] = key[i];
  }
  std::array<std::uint8_t, 64> inner = pad, outer = pad;
  for (std::size_t i = 0; i < pad.size(); ++i) { inner[i] ^= 0x36; outer[i] ^= 0x5c; }
  Sha256 first;
  first.update(inner.data(), inner.size());
  first.update(message);
  const Digest inner_digest = first.finish();
  Sha256 second;
  second.update(outer.data(), outer.size());
  second.update(inner_digest.data(), inner_digest.size());
  return second.finish();
}

inline std::string to_hex(const std::uint8_t* data, std::size_t size) {
  static constexpr char digits[] = "0123456789abcdef";
  std::string out;
  out.reserve(size * 2);
  for (std::size_t i = 0; i < size; ++i) { out += digits[data[i] >> 4]; out += digits[data[i] & 15]; }
  return out;
}
inline std::string to_hex(const Digest& digest) { return to_hex(digest.data(), digest.size()); }

// Lowercase hexadecimal text to bytes; false for anything else (odd length, a capital letter, a stray character).
inline bool from_hex(std::string_view text, std::string& out) {
  if (text.size() % 2 != 0) return false;
  out.clear();
  auto nibble = [](char c) -> int { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
  for (std::size_t i = 0; i < text.size(); i += 2) {
    const int high = nibble(text[i]), low = nibble(text[i + 1]);
    if (high < 0 || low < 0) return false;
    out += static_cast<char>(high * 16 + low);
  }
  return true;
}

// The same answer whatever the content: the time does not say how many leading characters matched.
inline bool same_text(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  unsigned char difference = 0;
  for (std::size_t i = 0; i < a.size(); ++i) difference = static_cast<unsigned char>(difference | (static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i])));
  return difference == 0;
}

inline Digest pbkdf2_block(std::string_view secret, const std::uint8_t* salt, std::size_t salt_size, std::uint32_t iterations) {
  const auto* key = reinterpret_cast<const std::uint8_t*>(secret.data());
  std::string message(reinterpret_cast<const char*>(salt), salt_size);
  message.append("\0\0\0\1", 4);
  Digest step = hmac_sha256(key, secret.size(), message);
  Digest out = step;
  for (std::uint32_t i = 1; i < iterations; ++i) {
    step = hmac_sha256(key, secret.size(), std::string_view(reinterpret_cast<const char*>(step.data()), step.size()));
    for (std::size_t j = 0; j < out.size(); ++j) out[j] = static_cast<std::uint8_t>(out[j] ^ step[j]);
  }
  return out;
}

using Key = std::array<std::uint8_t, 32>;
constexpr std::size_t kNonceBytes = 12;
constexpr std::size_t kTagBytes = 16;

namespace detail {

inline std::uint32_t load32(const std::uint8_t* p) { return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) | (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24); }
inline void store32(std::uint8_t* p, std::uint32_t v) { p[0] = static_cast<std::uint8_t>(v); p[1] = static_cast<std::uint8_t>(v >> 8); p[2] = static_cast<std::uint8_t>(v >> 16); p[3] = static_cast<std::uint8_t>(v >> 24); }
inline std::uint32_t rotl(std::uint32_t v, int n) { return (v << n) | (v >> (32 - n)); }

inline void quarter(std::uint32_t* x, int a, int b, int c, int d) {
  x[a] += x[b]; x[d] = rotl(x[d] ^ x[a], 16);
  x[c] += x[d]; x[b] = rotl(x[b] ^ x[c], 12);
  x[a] += x[b]; x[d] = rotl(x[d] ^ x[a], 8);
  x[c] += x[d]; x[b] = rotl(x[b] ^ x[c], 7);
}

// One 64-byte block of the ChaCha20 stream.
inline void chacha_block(const Key& key, std::uint32_t counter, const std::uint8_t* nonce, std::uint8_t out[64]) {
  std::uint32_t state[16] = {0x61707865u, 0x3320646eu, 0x79622d32u, 0x6b206574u, 0, 0, 0, 0, 0, 0, 0, 0, counter, load32(nonce), load32(nonce + 4), load32(nonce + 8)};
  for (int i = 0; i < 8; ++i) state[4 + i] = load32(key.data() + 4 * i);
  std::uint32_t x[16];
  for (int i = 0; i < 16; ++i) x[i] = state[i];
  for (int round = 0; round < 10; ++round) {
    quarter(x, 0, 4, 8, 12); quarter(x, 1, 5, 9, 13); quarter(x, 2, 6, 10, 14); quarter(x, 3, 7, 11, 15);
    quarter(x, 0, 5, 10, 15); quarter(x, 1, 6, 11, 12); quarter(x, 2, 7, 8, 13); quarter(x, 3, 4, 9, 14);
  }
  for (int i = 0; i < 16; ++i) store32(out + 4 * i, x[i] + state[i]);
}

// ChaCha20 applied to `data` (the same call encrypts and decrypts), the counter starting at `first_counter`.
inline std::string chacha_xor(const Key& key, std::uint32_t first_counter, const std::uint8_t* nonce, std::string_view data) {
  std::string out(data.size(), '\0');
  std::uint8_t block[64];
  for (std::size_t offset = 0; offset < data.size(); offset += 64) {
    chacha_block(key, first_counter + static_cast<std::uint32_t>(offset / 64), nonce, block);
    const std::size_t n = data.size() - offset < 64 ? data.size() - offset : 64;
    for (std::size_t i = 0; i < n; ++i) out[offset + i] = static_cast<char>(static_cast<std::uint8_t>(data[offset + i]) ^ block[i]);
  }
  return out;
}

// Poly1305 over `message` with a one-time key of 32 bytes (the 26-bit limb form, which needs nothing wider than 64 bits).
inline std::array<std::uint8_t, 16> poly1305(const std::uint8_t key[32], const std::string& message) {
  const std::uint32_t r0 = load32(key) & 0x3ffffffu;
  const std::uint32_t r1 = (load32(key + 3) >> 2) & 0x3ffff03u;
  const std::uint32_t r2 = (load32(key + 6) >> 4) & 0x3ffc0ffu;
  const std::uint32_t r3 = (load32(key + 9) >> 6) & 0x3f03fffu;
  const std::uint32_t r4 = (load32(key + 12) >> 8) & 0x00fffffu;
  const std::uint32_t s1 = r1 * 5, s2 = r2 * 5, s3 = r3 * 5, s4 = r4 * 5;
  std::uint32_t h0 = 0, h1 = 0, h2 = 0, h3 = 0, h4 = 0;
  const auto block = [&](const std::uint8_t* m, std::uint32_t hibit) {
    h0 += load32(m) & 0x3ffffffu;
    h1 += (load32(m + 3) >> 2) & 0x3ffffffu;
    h2 += (load32(m + 6) >> 4) & 0x3ffffffu;
    h3 += (load32(m + 9) >> 6) & 0x3ffffffu;
    h4 += (load32(m + 12) >> 8) | hibit;
    const std::uint64_t d0 = static_cast<std::uint64_t>(h0) * r0 + static_cast<std::uint64_t>(h1) * s4 + static_cast<std::uint64_t>(h2) * s3 + static_cast<std::uint64_t>(h3) * s2 + static_cast<std::uint64_t>(h4) * s1;
    std::uint64_t d1 = static_cast<std::uint64_t>(h0) * r1 + static_cast<std::uint64_t>(h1) * r0 + static_cast<std::uint64_t>(h2) * s4 + static_cast<std::uint64_t>(h3) * s3 + static_cast<std::uint64_t>(h4) * s2;
    std::uint64_t d2 = static_cast<std::uint64_t>(h0) * r2 + static_cast<std::uint64_t>(h1) * r1 + static_cast<std::uint64_t>(h2) * r0 + static_cast<std::uint64_t>(h3) * s4 + static_cast<std::uint64_t>(h4) * s3;
    std::uint64_t d3 = static_cast<std::uint64_t>(h0) * r3 + static_cast<std::uint64_t>(h1) * r2 + static_cast<std::uint64_t>(h2) * r1 + static_cast<std::uint64_t>(h3) * r0 + static_cast<std::uint64_t>(h4) * s4;
    std::uint64_t d4 = static_cast<std::uint64_t>(h0) * r4 + static_cast<std::uint64_t>(h1) * r3 + static_cast<std::uint64_t>(h2) * r2 + static_cast<std::uint64_t>(h3) * r1 + static_cast<std::uint64_t>(h4) * r0;
    std::uint32_t c = static_cast<std::uint32_t>(d0 >> 26); h0 = static_cast<std::uint32_t>(d0) & 0x3ffffffu;
    d1 += c; c = static_cast<std::uint32_t>(d1 >> 26); h1 = static_cast<std::uint32_t>(d1) & 0x3ffffffu;
    d2 += c; c = static_cast<std::uint32_t>(d2 >> 26); h2 = static_cast<std::uint32_t>(d2) & 0x3ffffffu;
    d3 += c; c = static_cast<std::uint32_t>(d3 >> 26); h3 = static_cast<std::uint32_t>(d3) & 0x3ffffffu;
    d4 += c; c = static_cast<std::uint32_t>(d4 >> 26); h4 = static_cast<std::uint32_t>(d4) & 0x3ffffffu;
    h0 += c * 5; c = h0 >> 26; h0 &= 0x3ffffffu; h1 += c;
  };
  const std::uint8_t* data = reinterpret_cast<const std::uint8_t*>(message.data());
  std::size_t left = message.size();
  while (left >= 16) { block(data, 1u << 24); data += 16; left -= 16; }
  if (left > 0) {
    std::uint8_t last[16] = {};
    for (std::size_t i = 0; i < left; ++i) last[i] = data[i];
    last[left] = 1;
    block(last, 0);
  }
  std::uint32_t c = h1 >> 26; h1 &= 0x3ffffffu; h2 += c;
  c = h2 >> 26; h2 &= 0x3ffffffu; h3 += c;
  c = h3 >> 26; h3 &= 0x3ffffffu; h4 += c;
  c = h4 >> 26; h4 &= 0x3ffffffu; h0 += c * 5;
  c = h0 >> 26; h0 &= 0x3ffffffu; h1 += c;
  std::uint32_t g0 = h0 + 5; c = g0 >> 26; g0 &= 0x3ffffffu;
  std::uint32_t g1 = h1 + c; c = g1 >> 26; g1 &= 0x3ffffffu;
  std::uint32_t g2 = h2 + c; c = g2 >> 26; g2 &= 0x3ffffffu;
  std::uint32_t g3 = h3 + c; c = g3 >> 26; g3 &= 0x3ffffffu;
  const std::uint32_t g4 = h4 + c - (1u << 26);
  std::uint32_t mask = (g4 >> 31) - 1;   // all ones when h >= 2^130 - 5 (the subtraction did not go below zero)
  g0 &= mask; g1 &= mask; g2 &= mask; g3 &= mask; const std::uint32_t g4m = g4 & mask;
  mask = ~mask;
  h0 = (h0 & mask) | g0; h1 = (h1 & mask) | g1; h2 = (h2 & mask) | g2; h3 = (h3 & mask) | g3; h4 = (h4 & mask) | g4m;
  const std::uint32_t w0 = h0 | (h1 << 26);
  const std::uint32_t w1 = (h1 >> 6) | (h2 << 20);
  const std::uint32_t w2 = (h2 >> 12) | (h3 << 14);
  const std::uint32_t w3 = (h3 >> 18) | (h4 << 8);
  std::uint64_t f = static_cast<std::uint64_t>(w0) + load32(key + 16);
  std::array<std::uint8_t, 16> tag{};
  store32(tag.data(), static_cast<std::uint32_t>(f));
  f = static_cast<std::uint64_t>(w1) + load32(key + 20) + (f >> 32);
  store32(tag.data() + 4, static_cast<std::uint32_t>(f));
  f = static_cast<std::uint64_t>(w2) + load32(key + 24) + (f >> 32);
  store32(tag.data() + 8, static_cast<std::uint32_t>(f));
  f = static_cast<std::uint64_t>(w3) + load32(key + 28) + (f >> 32);
  store32(tag.data() + 12, static_cast<std::uint32_t>(f));
  return tag;
}

inline void pad16(std::string& s) { while (s.size() % 16 != 0) s.push_back('\0'); }
inline void put64(std::string& s, std::uint64_t v) { for (int i = 0; i < 8; ++i) s.push_back(static_cast<char>((v >> (8 * i)) & 0xFF)); }

inline std::array<std::uint8_t, 16> aead_tag(const Key& key, const std::uint8_t* nonce, std::string_view aad, const std::string& cipher) {
  std::uint8_t one_time[64];
  chacha_block(key, 0, nonce, one_time);
  std::string mac(aad);
  pad16(mac);
  mac += cipher;
  pad16(mac);
  put64(mac, aad.size());
  put64(mac, cipher.size());
  return poly1305(one_time, mac);
}

inline bool same_bytes(const std::uint8_t* a, const std::uint8_t* b, std::size_t n) {
  std::uint8_t difference = 0;
  for (std::size_t i = 0; i < n; ++i) difference |= static_cast<std::uint8_t>(a[i] ^ b[i]);
  return difference == 0;
}

}  // namespace detail

// ChaCha20-Poly1305 with `aad` authenticated: the cipher text then the tag of 16 bytes.
inline std::string encrypt(const Key& key, const std::uint8_t nonce[kNonceBytes], std::string_view aad, std::string_view plain) {
  std::string cipher = detail::chacha_xor(key, 1, nonce, plain);
  const std::array<std::uint8_t, 16> tag = detail::aead_tag(key, nonce, aad, cipher);
  cipher.append(reinterpret_cast<const char*>(tag.data()), tag.size());
  return cipher;
}

// The reverse; false (and `plain` empty) when the tag does not fit: a wrong key, another name, or a value that was changed.
inline bool decrypt(const Key& key, const std::uint8_t nonce[kNonceBytes], std::string_view aad, std::string_view cipher_and_tag, std::string& plain) {
  plain.clear();
  if (cipher_and_tag.size() < kTagBytes) return false;
  const std::string cipher(cipher_and_tag.substr(0, cipher_and_tag.size() - kTagBytes));
  const std::array<std::uint8_t, 16> expected = detail::aead_tag(key, nonce, aad, cipher);
  if (!detail::same_bytes(expected.data(), reinterpret_cast<const std::uint8_t*>(cipher_and_tag.data()) + cipher.size(), kTagBytes)) return false;
  plain = detail::chacha_xor(key, 1, nonce, cipher);
  return true;
}

}  // namespace synwave::hmi::cardcrypto
