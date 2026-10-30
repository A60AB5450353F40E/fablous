// implementation-cpp/src/sha256.h
//
// Minimal dependency-free SHA-256 / double-SHA-256 plus hex helpers, for the
// CHIP's standalone tools. Public-domain style implementation; no OpenSSL.
//
// Kept separate from blockchain_test.cpp so the verifier reads as CHIP logic
// (ticks, ASERT, ABLA, subsidy, BIP-34) rather than hash plumbing.

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace crypto {

inline uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

struct Sha256 {
    uint32_t h[8];
    uint8_t buf[64];
    size_t buflen = 0;
    uint64_t total = 0;

    static constexpr uint32_t K[64] = {
        0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
        0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
        0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
        0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
        0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
        0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
        0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
        0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u,
    };

    Sha256() { reset(); }

    void reset() {
        static constexpr uint32_t init[8] = {
            0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,
            0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u,
        };
        std::memcpy(h, init, sizeof(h));
        buflen = 0;
        total = 0;
    }

    static uint32_t be32(const uint8_t *p) {
        return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
               (uint32_t(p[2]) << 8) | uint32_t(p[3]);
    }

    void transform(const uint8_t *p) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = be32(p + 4 * i);
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i-15], 7) ^ rotr(w[i-15], 18) ^ (w[i-15] >> 3);
            const uint32_t s1 = rotr(w[i-2], 17) ^ rotr(w[i-2], 19) ^ (w[i-2] >> 10);
            w[i] = w[i-16] + s0 + w[i-7] + s1;
        }
        uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const uint32_t ch = (e & f) ^ (~e & g);
            const uint32_t t1 = hh + S1 + ch + K[i] + w[i];
            const uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t t2 = S0 + maj;
            hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
        }
        h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
    }

    void update(const uint8_t *p, size_t n) {
        total += n;
        while (n > 0) {
            const size_t take = std::min(n, sizeof(buf) - buflen);
            std::memcpy(buf + buflen, p, take);
            buflen += take; p += take; n -= take;
            if (buflen == 64) { transform(buf); buflen = 0; }
        }
    }

    void final(uint8_t out[32]) {
        const uint64_t bits = total * 8;
        uint8_t pad[72] = {0x80};
        const size_t padlen = (buflen < 56) ? (56 - buflen) : (120 - buflen);
        update(pad, padlen);
        uint8_t lenbuf[8];
        for (int i = 0; i < 8; ++i) lenbuf[i] = uint8_t(bits >> (56 - 8 * i));
        update(lenbuf, 8);
        for (int i = 0; i < 8; ++i) {
            out[4*i+0] = uint8_t(h[i] >> 24);
            out[4*i+1] = uint8_t(h[i] >> 16);
            out[4*i+2] = uint8_t(h[i] >> 8);
            out[4*i+3] = uint8_t(h[i]);
        }
    }
};

inline void sha256(const uint8_t *p, size_t n, uint8_t out[32]) {
    Sha256 s; s.update(p, n); s.final(out);
}

inline void dsha256(const uint8_t *p, size_t n, uint8_t out[32]) {
    uint8_t tmp[32];
    sha256(p, n, tmp);
    sha256(tmp, 32, out);
}

// ---------------------------------------------------------------- hex helpers

inline std::string hex(const uint8_t *p, size_t n) {
    static const char *d = "0123456789abcdef";
    std::string s; s.reserve(n * 2);
    for (size_t i = 0; i < n; ++i) { s += d[p[i] >> 4]; s += d[p[i] & 0xf]; }
    return s;
}

// Display order (reversed) hex for an internal-order 32-byte hash.
inline std::string hashHex(const uint8_t h[32]) {
    uint8_t r[32];
    for (int i = 0; i < 32; ++i) r[i] = h[31 - i];
    return hex(r, 32);
}

// Parse a display-order 64-char hex hash into internal order.
inline bool parseHash(const std::string &s, uint8_t out[32]) {
    auto v = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string t;
    for (char c : s) if (c != ' ' && c != '\t' && c != '\n' && c != '\r') t += c;
    if (t.size() == 66 && t[0] == '0' && (t[1] == 'x' || t[1] == 'X')) t = t.substr(2);
    if (t.size() != 64) return false;
    for (int i = 0; i < 32; ++i) {
        const int hi = v(t[2*i]), lo = v(t[2*i+1]);
        if (hi < 0 || lo < 0) return false;
        out[31 - i] = uint8_t((hi << 4) | lo);
    }
    return true;
}

} // namespace crypto
