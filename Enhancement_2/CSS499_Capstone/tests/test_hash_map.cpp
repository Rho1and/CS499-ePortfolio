#include <array>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <unordered_map>

#include "abcu/HashMap.h"
#include "test_framework.h"

using namespace abcu;

static bool isPowerOfTwo(std::size_t n) { return n != 0 && (n & (n - 1)) == 0; }

TEST(hashmap_insert_find_and_duplicates) {
    HashMap<int, std::string> map;
    CHECK(map.find(1) == nullptr);
    const auto first = map.insert(1, "one");
    CHECK(first.second);
    CHECK_EQ(*first.first, std::string("one"));
    const auto second = map.insert(1, "uno");
    CHECK(!second.second);
    CHECK_EQ(*second.first, std::string("one"));  // the stored value is left alone
    CHECK_EQ(*map.find(1), std::string("one"));
    CHECK(map.find(2) == nullptr);
    CHECK_EQ(map.size(), std::size_t(1));
}

TEST(hashmap_matches_unordered_map_under_random_inserts_for_integer_keys) {
    std::mt19937_64 rng(5);
    HashMap<std::int64_t, int> map;
    std::unordered_map<std::int64_t, int> model;
    for (int i = 0; i < 20000; ++i) {
        // negative numbers, small numbers, and numbers far apart
        const std::int64_t key = static_cast<std::int64_t>(rng() % 3000) - 1500 + ((i % 3 == 0) ? (std::int64_t{1} << 40) : 0);
        CHECK_EQ(map.insert(key, i).second, model.emplace(key, i).second);
        CHECK(isPowerOfTwo(map.bucketCount()));
        CHECK(map.bucketCount() >= 2 * map.size());
    }
    CHECK_EQ(map.size(), model.size());
    for (const auto& entry : model) {
        const int* found = map.find(entry.first);
        CHECK(found != nullptr);
        if (found) CHECK_EQ(*found, entry.second);
    }
    for (std::int64_t missing = 2000; missing < 2100; ++missing) CHECK(map.find(missing) == nullptr);
}

TEST(hashmap_sequential_keys_all_land_and_are_found) {
    HashMap<std::uint32_t, std::uint32_t> map;
    for (std::uint32_t i = 0; i < 100000; ++i) map.insert(i, i * 2);
    for (std::uint32_t i = 0; i < 100000; ++i) {
        const std::uint32_t* found = map.find(i);
        CHECK(found != nullptr);
        if (found) CHECK_EQ(*found, i * 2);
    }
    CHECK(map.find(100000) == nullptr);
}

TEST(hashmap_string_keys_and_const_find) {
    HashMap<std::string, int> map;
    for (int i = 0; i < 5000; ++i) map.insert("key" + std::to_string(i), i);
    const HashMap<std::string, int>& view = map;
    for (int i = 0; i < 5000; ++i) {
        const int* found = view.find("key" + std::to_string(i));
        CHECK(found != nullptr);
        if (found) CHECK_EQ(*found, i);
    }
    CHECK(view.find("key5000") == nullptr);
    CHECK(view.find("") == nullptr);
    map.insert("", -1);
    CHECK_EQ(*view.find(""), -1);
}

TEST(hashmap_character_array_keys_are_compared_by_content) {
    HashMap<std::array<char, 3>, int> map;
    map.insert({'A', 'B', 'C'}, 1);
    map.insert({'A', 'B', 'D'}, 2);
    const std::array<char, 3> copy = {'A', 'B', 'C'};  // a different array with the same content
    CHECK_EQ(*map.find(copy), 1);
    CHECK_EQ(*map.find({'A', 'B', 'D'}), 2);
    CHECK(map.find({'A', 'B', 'E'}) == nullptr);
}

TEST(hashmap_floating_point_keys_treat_positive_and_negative_zero_as_one_key) {
    HashMap<double, int> map;
    CHECK(map.insert(0.0, 1).second);
    CHECK(!map.insert(-0.0, 2).second);  // -0.0 == 0.0, so it is the same key
    CHECK_EQ(*map.find(-0.0), 1);
    map.insert(0.5, 3);
    map.insert(-0.5, 4);
    CHECK_EQ(*map.find(0.5), 3);
    CHECK_EQ(*map.find(-0.5), 4);
    CHECK(map.find(0.25) == nullptr);

    HashMap<float, int> floats;
    CHECK(floats.insert(0.0f, 1).second);
    CHECK(!floats.insert(-0.0f, 2).second);
    floats.insert(1.5f, 3);
    CHECK_EQ(*floats.find(1.5f), 3);
}

TEST(hashmap_reserve_means_no_resize_and_values_can_be_move_only) {
    HashMap<int, std::unique_ptr<int>> map;
    map.reserve(1000);
    const std::size_t buckets = map.bucketCount();
    CHECK(buckets >= 2000);
    for (int i = 0; i < 1000; ++i) map.insert(i, std::make_unique<int>(i * 3));
    CHECK_EQ(map.bucketCount(), buckets);
    for (int i = 0; i < 1000; ++i) CHECK_EQ(**map.find(i), i * 3);

    // growing past the reserved size must move the values correctly
    for (int i = 1000; i < 5000; ++i) map.insert(i, std::make_unique<int>(i * 3));
    for (int i = 0; i < 5000; ++i) CHECK_EQ(**map.find(i), i * 3);
}

TEST(hashmap_clear_removes_everything_and_keeps_the_table_size) {
    HashMap<int, int> map;
    for (int i = 0; i < 1000; ++i) map.insert(i, i);
    const std::size_t buckets = map.bucketCount();
    map.clear();
    CHECK_EQ(map.size(), std::size_t(0));
    CHECK_EQ(map.bucketCount(), buckets);
    CHECK(map.find(5) == nullptr);
    CHECK(map.insert(5, 50).second);
    CHECK_EQ(*map.find(5), 50);
}

// The hash must agree with equality: keys that are equal must give equal integers
TEST(hash_equal_keys_give_equal_integers) {
    CHECK_EQ(toInteger(std::string("AB")), toInteger(std::string("AB")));
    CHECK(toInteger(std::string("AB")) != toInteger(std::string("BA")));
    CHECK_EQ(toInteger(0.0), toInteger(-0.0));
    CHECK_EQ(toInteger(0.0f), toInteger(-0.0f));
    CHECK_EQ(toInteger(std::array<char, 2>{'A', 'B'}), toInteger(std::string("AB")));
    CHECK(fibonacciIndex(12345, 10) < 1024);
    CHECK(fibonacciIndex(~std::uint64_t{0}, 4) < 16);
}

TEST(hashmap_for_each_visits_every_entry_once_and_can_change_values) {
    HashMap<int, int> map;
    for (int i = 0; i < 300; ++i) map.insert(i, i);
    int visited = 0;
    long sum = 0;
    map.forEach([&](const int& key, int& value) {
        ++visited;
        sum += key;
        value += 1;
    });
    CHECK_EQ(visited, 300);
    CHECK_EQ(sum, 299L * 300 / 2);
    CHECK_EQ(*map.find(7), 8);
}
