#include "common/password_hasher.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include "common/config.h"

namespace {
    using Block = std::array<std::uint8_t, 64>;
    using Digest = std::array<std::uint8_t, 32>;
    using State = std::array<std::uint32_t, 8>;

    constexpr std::array<std::uint32_t, 64> ROUND_CONSTANTS = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };

    constexpr State INITIAL_STATE = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c,
        0x1f83d9ab, 0x5be0cd19 };

    constexpr std::uint32_t rotateRight(std::uint32_t value, int bits) { return (value >> bits) | (value << (32 - bits)); }

    void compress(State& state, const std::uint8_t* chunk) {
        std::array<std::uint32_t, 64> schedule{};
        std::uint32_t* w = schedule.data();
        const std::uint32_t* k = ROUND_CONSTANTS.data();
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<std::uint32_t>(chunk[i * 4]) << 24) | (static_cast<std::uint32_t>(chunk[i * 4 + 1]) << 16)
                | (static_cast<std::uint32_t>(chunk[i * 4 + 2]) << 8) | static_cast<std::uint32_t>(chunk[i * 4 + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            const std::uint32_t s0 = rotateRight(w[i - 15], 7) ^ rotateRight(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = rotateRight(w[i - 2], 17) ^ rotateRight(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        std::uint32_t* h = state.data();
        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const std::uint32_t first = hh + (rotateRight(e, 6) ^ rotateRight(e, 11) ^ rotateRight(e, 25))
                + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const std::uint32_t second = (rotateRight(a, 2) ^ rotateRight(a, 13) ^ rotateRight(a, 22))
                + ((a & b) ^ (a & c) ^ (b & c));
            hh = g;
            g = f;
            f = e;
            e = d + first;
            d = c;
            c = b;
            b = a;
            a = first + second;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }

    class Sha256 {
    private:
        State state = INITIAL_STATE;
        Block buffer{};
        std::size_t buffered = 0;
        std::uint64_t totalBytes = 0;

    public:
        void update(const std::uint8_t* data, std::size_t size) {
            totalBytes += size;
            while (size > 0) {
                const std::size_t take = std::min(size, buffer.size() - buffered);
                std::copy(data, data + take, buffer.begin() + static_cast<std::ptrdiff_t>(buffered));
                buffered += take;
                data += take;
                size -= take;
                if (buffered == buffer.size()) {
                    compress(state, buffer.data());
                    buffered = 0;
                }
            }
        }

        void update(std::string_view text) {
            update(reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
        }

        Digest finish() {
            const std::uint64_t bitLength = totalBytes * 8;
            const std::uint8_t one = 0x80;
            update(&one, 1);
            const std::uint8_t zero = 0;
            while (buffered != 56) update(&zero, 1);
            std::array<std::uint8_t, 8> length{};
            for (std::size_t i = 0; i < 8; ++i) length[i] = static_cast<std::uint8_t>(bitLength >> (56 - 8 * i));
            update(length.data(), length.size());
            Digest digest{};
            for (std::size_t i = 0; i < 8; ++i) {
                digest[i * 4] = static_cast<std::uint8_t>(state[i] >> 24);
                digest[i * 4 + 1] = static_cast<std::uint8_t>(state[i] >> 16);
                digest[i * 4 + 2] = static_cast<std::uint8_t>(state[i] >> 8);
                digest[i * 4 + 3] = static_cast<std::uint8_t>(state[i]);
            }
            return digest;
        }
    };

    Digest sha256(std::string_view data) {
        Sha256 hash;
        hash.update(data);
        return hash.finish();
    }

    class HmacSha256 {
    private:
        Sha256 inner;
        Sha256 outer;

    public:
        explicit HmacSha256(std::string_view key) {
            Block padded{};
            if (key.size() > padded.size()) {
                const Digest shortened = sha256(key);
                std::copy(shortened.begin(), shortened.end(), padded.begin());
            }
            else {
                std::copy(key.begin(), key.end(), padded.begin());
            }
            Block inside = padded;
            Block outside = padded;
            for (std::size_t i = 0; i < padded.size(); ++i) {
                inside[i] ^= 0x36;
                outside[i] ^= 0x5c;
            }
            inner.update(inside.data(), inside.size());
            outer.update(outside.data(), outside.size());
        }

        Digest compute(const std::uint8_t* data, std::size_t size) const {
            Sha256 first = inner;
            first.update(data, size);
            const Digest innerDigest = first.finish();
            Sha256 second = outer;
            second.update(innerDigest.data(), innerDigest.size());
            return second.finish();
        }
    };

    std::string toHex(const std::uint8_t* data, std::size_t size) {
        static const char* const digits = "0123456789abcdef";
        std::string result;
        result.reserve(size * 2);
        for (std::size_t i = 0; i < size; ++i) {
            result += digits[data[i] >> 4];
            result += digits[data[i] & 0x0F];
        }
        return result;
    }

    bool isHex(std::string_view text) {
        return std::all_of(text.begin(), text.end(), [](char symbol) {
            return (symbol >= '0' && symbol <= '9') || (symbol >= 'a' && symbol <= 'f');
        });
    }

    bool sameText(std::string_view first, std::string_view second) {
        if (first.size() != second.size()) return false;
        unsigned char difference = 0;
        for (std::size_t i = 0; i < first.size(); ++i) {
            difference |= static_cast<unsigned char>(first[i]) ^ static_cast<unsigned char>(second[i]);
        }
        return difference == 0;
    }

    std::string randomSalt() {
        std::random_device source;
        std::array<std::uint8_t, SALT_BYTES> salt{};
        for (auto& byte : salt) byte = static_cast<std::uint8_t>(source() & 0xFF);
        return std::string(reinterpret_cast<const char*>(salt.data()), salt.size());
    }

    std::string decodeHex(std::string_view hex) {
        std::string result;
        for (std::size_t i = 0; i + 1 < hex.size(); i += 2) {
            const auto digit = [](char symbol) { return symbol <= '9' ? symbol - '0' : symbol - 'a' + 10; };
            result += static_cast<char>(digit(hex[i]) * 16 + digit(hex[i + 1]));
        }
        return result;
    }
}

namespace passwords {
    std::string sha256Hex(std::string_view data) {
        const Digest digest = sha256(data);
        return toHex(digest.data(), digest.size());
    }

    std::string pbkdf2Hex(std::string_view password, std::string_view salt, int iterations) {
        const HmacSha256 mac(password);
        std::string message(salt);
        message.append({ '\0', '\0', '\0', '\x01' });
        Digest block = mac.compute(reinterpret_cast<const std::uint8_t*>(message.data()), message.size());
        Digest result = block;
        for (int i = 1; i < iterations; ++i) {
            block = mac.compute(block.data(), block.size());
            for (std::size_t j = 0; j < result.size(); ++j) result[j] ^= block[j];
        }
        return toHex(result.data(), result.size());
    }
}

std::string hashPassword(std::string_view password) {
    const std::string salt = randomSalt();
    return toHex(reinterpret_cast<const std::uint8_t*>(salt.data()), salt.size()) + PASSWORD_HASH_SEPARATOR
        + passwords::pbkdf2Hex(password, salt, PASSWORD_HASH_ITERATIONS);
}

bool isValidPasswordHash(std::string_view stored) {
    const std::size_t separator = stored.find(PASSWORD_HASH_SEPARATOR);
    if (separator == std::string_view::npos) return stored.size() == LEGACY_HASH_LENGTH && isHex(stored);
    return separator == SALT_BYTES * 2 && stored.size() == separator + 1 + DERIVED_KEY_BYTES * 2
        && isHex(stored.substr(0, separator)) && isHex(stored.substr(separator + 1));
}

bool verifyPassword(std::string_view password, std::string_view stored) {
    if (!isValidPasswordHash(stored)) return false;
    const std::size_t separator = stored.find(PASSWORD_HASH_SEPARATOR);
    if (separator == std::string_view::npos) return sameText(passwords::sha256Hex(password), stored);
    const std::string salt = decodeHex(stored.substr(0, separator));
    return sameText(passwords::pbkdf2Hex(password, salt, PASSWORD_HASH_ITERATIONS), stored.substr(separator + 1));
}

const std::string& defaultClientPasswordHash() {
    static const std::string hash = hashPassword(DEFAULT_CLIENT_CODE);
    return hash;
}
