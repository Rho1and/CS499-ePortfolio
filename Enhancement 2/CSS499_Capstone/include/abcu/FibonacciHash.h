#pragma once

#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace abcu {

// Fibonacci hashing for HashMap: toInteger reduces a key to an integer, then fibonacciIndex
// turns that integer into a bucket number

inline constexpr std::uint64_t kGoldenRatio64 = 0x9E3779B97F4A7C15ull;  // 2^64 / golden ratio, rounded to odd

template <typename T>
struct IsCharacterArray : std::false_type {};
template <std::size_t N>
struct IsCharacterArray<std::array<char, N>> : std::true_type {};

template <typename K>
concept Hashable = std::integral<K> || std::same_as<K, float> || std::same_as<K, double> ||
                   IsCharacterArray<K>::value || std::convertible_to<const K&, std::string_view>;

// FNV-1a over the bytes: reduces a string to one integer
constexpr std::uint64_t hashBytes(const char* data, std::size_t size) noexcept {
    std::uint64_t hash = 14695981039346656037ull;
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= static_cast<unsigned char>(data[i]);
        hash *= 1099511628211ull;
    }
    return hash;
}

/*
 * Function: toInteger
 * -------------------
 * Step 1 of the hash: reduces a key to one 64-bit integer. Keys that compare equal always
 * give the same integer.
 *
 * Supported key types: integers, float, double, std::string (and anything that converts
 * to std::string_view) and std::array<char, N>. Other types need their own conversion.
 *
 * Parameters:
 *  - key: the key to reduce
 *
 * Returns:
 *  - the integer for the key
 */
template <Hashable K>
constexpr std::uint64_t toInteger(const K& key) noexcept {
    if constexpr (std::integral<K>) {
        return static_cast<std::uint64_t>(key);
    } else if constexpr (std::same_as<K, float>) {
        const float value = (key == 0.0f) ? 0.0f : key;  // -0.0 equals 0.0, so it must hash the same
        return std::bit_cast<std::uint32_t>(value);
    } else if constexpr (std::same_as<K, double>) {
        const double value = (key == 0.0) ? 0.0 : key;
        return std::bit_cast<std::uint64_t>(value);
    } else if constexpr (IsCharacterArray<K>::value) {
        return hashBytes(key.data(), key.size());
    } else {
        const std::string_view text = key;
        return hashBytes(text.data(), text.size());
    }
}

/*
 * Function: fibonacciIndex
 * ------------------------
 * Step 2 of the hash: multiplies the integer by 2^64 divided by the golden ratio and keeps
 * the top bits. The multiplication spreads neighbouring integers far apart, and the top
 * bits are the best mixed.
 *
 * Parameters:
 *  - value: the integer from toInteger
 *  - bits: how many bits of bucket number to keep, from 1 to 63
 *
 * Returns:
 *  - the bucket number, from 0 to 2^bits - 1
 */
constexpr std::size_t fibonacciIndex(std::uint64_t value, unsigned bits) noexcept {
    return static_cast<std::size_t>((value * kGoldenRatio64) >> (64 - bits));
}

}  // namespace abcu
