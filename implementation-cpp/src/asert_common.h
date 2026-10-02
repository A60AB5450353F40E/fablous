// implementation-cpp/src/asert_common.h
// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2016 The Bitcoin Core developers
// Copyright (c) 2017-2021 The Bitcoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

// Stand-alone, header-only replacement for the small subset of arith_uint256 /
// uint256 / crypto/common.h / util/strencodings.h that the ASERT calculation
// needs. The public API and semantics of base_uint / arith_uint256 are kept
// identical to the originals, but:
//   - everything is inline (no explicit template instantiation),
//   - the uint256 round-trip in GetHex()/SetHex() is folded directly into the
//     little-endian limb array (byte-identical output),
//   - the bitwise ops (^=, &=, |= and friends) and getdouble() are omitted
//     since ASERT does not use them,
//   - the operator/=() bit-set uses `1u` instead of `1` to avoid signed-shift
//     UB (result identical).

#pragma once

#include <cassert>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>

// ---- helpers (originally crypto/common.h / util/strencodings.h) ----

inline uint32_t ReadLE32(const uint8_t *ptr) {
    return uint32_t(ptr[0]) | (uint32_t(ptr[1]) << 8) |
           (uint32_t(ptr[2]) << 16) | (uint32_t(ptr[3]) << 24);
}

inline void WriteLE32(uint8_t *ptr, uint32_t x) {
    ptr[0] = uint8_t(x);
    ptr[1] = uint8_t(x >> 8);
    ptr[2] = uint8_t(x >> 16);
    ptr[3] = uint8_t(x >> 24);
}

inline int HexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

inline bool IsSpace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' ||
           c == '\v';
}

inline char ToLower(uint8_t c) {
    return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : char(c);
}

// Difficulty relative to the genesis difficulty-1 target (1.0 at
// nBits == 0x1d00ffff), matching BCHN's RPC getdifficulty.
inline double GetDifficulty(uint32_t nBits) {
    int nShift = (nBits >> 24) & 0xff;
    double dDiff = double(0x0000ffff) / double(nBits & 0x00ffffff);

    while (nShift < 29) {
        dDiff *= 256.0;
        nShift++;
    }
    while (nShift > 29) {
        dDiff /= 256.0;
        nShift--;
    }

    return dDiff;
}

class uint_error : public std::runtime_error {
public:
    explicit uint_error(const std::string &str) : std::runtime_error(str) {}
};

/** Template base class for unsigned big integers. */
template <unsigned int BITS> class base_uint {
protected:
    static constexpr int WIDTH = BITS / 32;
    uint32_t pn[WIDTH];

public:
    base_uint() {
        static_assert(
            BITS / 32 > 0 && BITS % 32 == 0,
            "Template parameter BITS must be a positive multiple of 32.");

        for (int i = 0; i < WIDTH; i++) {
            pn[i] = 0;
        }
    }

    base_uint(const base_uint &b) {
        static_assert(
            BITS / 32 > 0 && BITS % 32 == 0,
            "Template parameter BITS must be a positive multiple of 32.");

        for (int i = 0; i < WIDTH; i++) {
            pn[i] = b.pn[i];
        }
    }

    base_uint &operator=(const base_uint &b) {
        for (int i = 0; i < WIDTH; i++) {
            pn[i] = b.pn[i];
        }
        return *this;
    }

    base_uint(uint64_t b) {
        static_assert(
            BITS / 32 > 0 && BITS % 32 == 0,
            "Template parameter BITS must be a positive multiple of 32.");

        pn[0] = (unsigned int)b;
        pn[1] = (unsigned int)(b >> 32);
        for (int i = 2; i < WIDTH; i++) {
            pn[i] = 0;
        }
    }

    explicit base_uint(const std::string &str) { SetHex(str); }

    const base_uint operator~() const {
        base_uint ret;
        for (int i = 0; i < WIDTH; i++) {
            ret.pn[i] = ~pn[i];
        }
        return ret;
    }

    const base_uint operator-() const {
        base_uint ret;
        for (int i = 0; i < WIDTH; i++) {
            ret.pn[i] = ~pn[i];
        }
        ++ret;
        return ret;
    }

    base_uint &operator=(uint64_t b) {
        pn[0] = (unsigned int)b;
        pn[1] = (unsigned int)(b >> 32);
        for (int i = 2; i < WIDTH; i++) {
            pn[i] = 0;
        }
        return *this;
    }

    base_uint &operator<<=(unsigned int shift) {
        base_uint a(*this);
        for (int i = 0; i < WIDTH; i++) {
            pn[i] = 0;
        }
        int k = shift / 32;
        shift = shift % 32;
        for (int i = 0; i < WIDTH; i++) {
            if (i + k + 1 < WIDTH && shift != 0) {
                pn[i + k + 1] |= (a.pn[i] >> (32 - shift));
            }
            if (i + k < WIDTH) {
                pn[i + k] |= (a.pn[i] << shift);
            }
        }
        return *this;
    }

    base_uint &operator>>=(unsigned int shift) {
        base_uint a(*this);
        for (int i = 0; i < WIDTH; i++) {
            pn[i] = 0;
        }
        int k = shift / 32;
        shift = shift % 32;
        for (int i = 0; i < WIDTH; i++) {
            if (i - k - 1 >= 0 && shift != 0) {
                pn[i - k - 1] |= (a.pn[i] << (32 - shift));
            }
            if (i - k >= 0) {
                pn[i - k] |= (a.pn[i] >> shift);
            }
        }
        return *this;
    }

    base_uint &operator+=(const base_uint &b) {
        uint64_t carry = 0;
        for (int i = 0; i < WIDTH; i++) {
            uint64_t n = carry + pn[i] + b.pn[i];
            pn[i] = n & 0xffffffff;
            carry = n >> 32;
        }
        return *this;
    }

    base_uint &operator-=(const base_uint &b) {
        *this += -b;
        return *this;
    }

    base_uint &operator+=(uint64_t b64) {
        base_uint b;
        b = b64;
        *this += b;
        return *this;
    }

    base_uint &operator-=(uint64_t b64) {
        base_uint b;
        b = b64;
        *this += -b;
        return *this;
    }

    base_uint &operator*=(uint32_t b32) {
        uint64_t carry = 0;
        for (int i = 0; i < WIDTH; i++) {
            uint64_t n = carry + (uint64_t)b32 * pn[i];
            pn[i] = n & 0xffffffff;
            carry = n >> 32;
        }
        return *this;
    }

    base_uint &operator*=(const base_uint &b) {
        base_uint a;
        for (int j = 0; j < WIDTH; j++) {
            uint64_t carry = 0;
            for (int i = 0; i + j < WIDTH; i++) {
                uint64_t n = carry + a.pn[i + j] + (uint64_t)pn[j] * b.pn[i];
                a.pn[i + j] = n & 0xffffffff;
                carry = n >> 32;
            }
        }
        *this = a;
        return *this;
    }

    base_uint &operator/=(const base_uint &b) {
        // make a copy, so we can shift.
        base_uint div = b;
        // make a copy, so we can subtract.
        base_uint num = *this;
        // the quotient.
        *this = 0;
        int num_bits = num.bits();
        int div_bits = div.bits();
        if (div_bits == 0) {
            throw uint_error("Division by zero");
        }
        // the result is certainly 0.
        if (div_bits > num_bits) {
            return *this;
        }
        int shift = num_bits - div_bits;
        // shift so that div and num align.
        div <<= shift;
        while (shift >= 0) {
            if (num >= div) {
                num -= div;
                // set a bit of the result.
                pn[shift / 32] |= (1u << (shift & 31));
            }
            // shift back.
            div >>= 1;
            shift--;
        }
        // num now contains the remainder of the division.
        return *this;
    }

    base_uint &operator++() {
        // prefix operator
        int i = 0;
        while (i < WIDTH && ++pn[i] == 0) {
            i++;
        }
        return *this;
    }

    const base_uint operator++(int) {
        // postfix operator
        const base_uint ret = *this;
        ++(*this);
        return ret;
    }

    base_uint &operator--() {
        // prefix operator
        int i = 0;
        while (i < WIDTH && --pn[i] == std::numeric_limits<uint32_t>::max()) {
            i++;
        }
        return *this;
    }

    const base_uint operator--(int) {
        // postfix operator
        const base_uint ret = *this;
        --(*this);
        return ret;
    }

    int CompareTo(const base_uint &b) const {
        for (int i = WIDTH - 1; i >= 0; i--) {
            if (pn[i] < b.pn[i]) {
                return -1;
            }
            if (pn[i] > b.pn[i]) {
                return 1;
            }
        }
        return 0;
    }

    bool EqualTo(uint64_t b) const {
        for (int i = WIDTH - 1; i >= 2; i--) {
            if (pn[i]) {
                return false;
            }
        }
        if (pn[1] != (b >> 32)) {
            return false;
        }
        if (pn[0] != (b & 0xfffffffful)) {
            return false;
        }
        return true;
    }

    friend inline const base_uint operator+(const base_uint &a,
                                            const base_uint &b) {
        return base_uint(a) += b;
    }
    friend inline const base_uint operator-(const base_uint &a,
                                            const base_uint &b) {
        return base_uint(a) -= b;
    }
    friend inline const base_uint operator*(const base_uint &a,
                                            const base_uint &b) {
        return base_uint(a) *= b;
    }
    friend inline const base_uint operator/(const base_uint &a,
                                            const base_uint &b) {
        return base_uint(a) /= b;
    }
    friend inline const base_uint operator>>(const base_uint &a, int shift) {
        return base_uint(a) >>= shift;
    }
    friend inline const base_uint operator<<(const base_uint &a, int shift) {
        return base_uint(a) <<= shift;
    }
    friend inline const base_uint operator*(const base_uint &a, uint32_t b) {
        return base_uint(a) *= b;
    }
    friend inline bool operator==(const base_uint &a, const base_uint &b) {
        return memcmp(a.pn, b.pn, sizeof(a.pn)) == 0;
    }
    friend inline bool operator!=(const base_uint &a, const base_uint &b) {
        return memcmp(a.pn, b.pn, sizeof(a.pn)) != 0;
    }
    friend inline bool operator>(const base_uint &a, const base_uint &b) {
        return a.CompareTo(b) > 0;
    }
    friend inline bool operator<(const base_uint &a, const base_uint &b) {
        return a.CompareTo(b) < 0;
    }
    friend inline bool operator>=(const base_uint &a, const base_uint &b) {
        return a.CompareTo(b) >= 0;
    }
    friend inline bool operator<=(const base_uint &a, const base_uint &b) {
        return a.CompareTo(b) <= 0;
    }
    friend inline bool operator==(const base_uint &a, uint64_t b) {
        return a.EqualTo(b);
    }
    friend inline bool operator!=(const base_uint &a, uint64_t b) {
        return !a.EqualTo(b);
    }

    std::string GetHex() const {
        // Reimplementation of ArithToUint256 + base_blob::GetHex: emit
        // big-endian (MSB-first) hex of the little-endian limb array.
        static const char hexdigits[] = "0123456789abcdef";
        std::string s;
        s.reserve(BITS / 4);
        for (int i = WIDTH - 1; i >= 0; --i) {
            for (int b = 3; b >= 0; --b) {
                const uint8_t byte = uint8_t(pn[i] >> (8 * b));
                s.push_back(hexdigits[byte >> 4]);
                s.push_back(hexdigits[byte & 0xf]);
            }
        }
        return s;
    }

    void SetHex(const char *psz) {
        // Reimplementation of base_blob::SetHex + uint256S + UintToArith256,
        // applied directly to the little-endian limb array (no uint256 round
        // trip). Parses hex MSB-first and stores limbs little-endian,
        // byte-for-byte equivalent to the original.
        while (IsSpace(*psz)) {
            psz++;
        }

        // skip 0x
        if (psz[0] == '0' && ToLower(uint8_t(psz[1])) == 'x') {
            psz += 2;
        }

        uint8_t bytes[BITS / 8];
        std::memset(bytes, 0, sizeof(bytes));

        // hex string to limbs
        const char *const pbegin = psz;
        while (HexDigit(*psz) != -1) {
            psz++;
        }

        psz--;
        uint8_t *p1 = bytes;
        const uint8_t *const pend = bytes + sizeof(bytes);
        while (psz >= pbegin && p1 < pend) {
            *p1 = uint8_t(HexDigit(*psz--));
            if (psz >= pbegin) {
                *p1 |= uint8_t(HexDigit(*psz--) << 4);
            }
            ++p1;
        }

        // clear remaining bytes, if any
        while (p1 < pend) {
            *p1++ = 0;
        }

        for (int i = 0; i < WIDTH; i++) {
            pn[i] = ReadLE32(bytes + i * 4);
        }
    }

    void SetHex(const std::string &str) { SetHex(str.c_str()); }

    std::string ToString() const { return (GetHex()); }

    unsigned int size() const { return sizeof(pn); }

    /**
     * Returns the position of the highest bit set plus one, or zero if the
     * value is zero.
     */
    unsigned int bits() const {
        for (int pos = WIDTH - 1; pos >= 0; pos--) {
            if (pn[pos]) {
                for (int nbits = 31; nbits > 0; nbits--) {
                    if (pn[pos] & 1U << nbits) {
                        return 32 * pos + nbits + 1;
                    }
                }
                return 32 * pos + 1;
            }
        }
        return 0;
    }

    uint64_t GetLow64() const {
        static_assert(WIDTH >= 2, "Assertion WIDTH >= 2 failed (WIDTH = BITS / "
                                  "32). BITS is a template parameter.");
        return pn[0] | uint64_t(pn[1]) << 32;
    }
};

/** 256-bit unsigned big integer. */
class arith_uint256 : public base_uint<256> {
public:
    arith_uint256() {}
    arith_uint256(const base_uint<256> &b) : base_uint<256>(b) {}
    arith_uint256(uint64_t b) : base_uint<256>(b) {}
    explicit arith_uint256(const std::string &str) : base_uint<256>(str) {}

    /**
     * The "compact" format is a representation of a whole number N using an
     * unsigned 32bit number similar to a floating point format.
     * The most significant 8 bits are the unsigned exponent of base 256.
     * This exponent can be thought of as "number of bytes of N".
     * The lower 23 bits are the mantissa.
     * Bit number 24 (0x800000) represents the sign of N.
     * N = (-1^sign) * mantissa * 256^(exponent-3)
     *
     * Satoshi's original implementation used BN_bn2mpi() and BN_mpi2bn().
     * MPI uses the most significant bit of the first byte as sign.
     * Thus 0x1234560000 is compact (0x05123456)
     * and  0xc0de000000 is compact (0x0600c0de)
     *
     * Bitcoin only uses this "compact" format for encoding difficulty targets,
     * which are unsigned 256bit quantities. Thus, all the complexities of the
     * sign bit and using base 256 are probably an implementation accident.
     */
    arith_uint256 &SetCompact(uint32_t nCompact, bool *pfNegative = nullptr,
                              bool *pfOverflow = nullptr) {
        int nSize = nCompact >> 24;
        uint32_t nWord = nCompact & 0x007fffff;
        if (nSize <= 3) {
            nWord >>= 8 * (3 - nSize);
            *this = nWord;
        } else {
            *this = nWord;
            *this <<= 8 * (nSize - 3);
        }
        if (pfNegative) {
            *pfNegative = nWord != 0 && (nCompact & 0x00800000) != 0;
        }
        if (pfOverflow) {
            *pfOverflow =
                nWord != 0 && ((nSize > 34) || (nWord > 0xff && nSize > 33) ||
                               (nWord > 0xffff && nSize > 32));
        }
        return *this;
    }

    uint32_t GetCompact(bool fNegative = false) const {
        int nSize = (bits() + 7) / 8;
        uint32_t nCompact = 0;
        if (nSize <= 3) {
            nCompact = GetLow64() << 8 * (3 - nSize);
        } else {
            arith_uint256 bn = *this >> 8 * (nSize - 3);
            nCompact = bn.GetLow64();
        }
        // The 0x00800000 bit denotes the sign.
        // Thus, if it is already set, divide the mantissa by 256 and increase
        // the exponent.
        if (nCompact & 0x00800000) {
            nCompact >>= 8;
            nSize++;
        }
        assert((nCompact & ~0x007fffff) == 0);
        assert(nSize < 256);
        nCompact |= nSize << 24;
        nCompact |= (fNegative && (nCompact & 0x007fffff) ? 0x00800000 : 0);
        return nCompact;
    }
};
