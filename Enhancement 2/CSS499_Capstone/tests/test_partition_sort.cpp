#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "abcu/Course.h"
#include "abcu/PartitionSort.h"
#include "test_framework.h"

using namespace abcu;

// ---- test class 1: words, partitioned by first letter (a char partition) ----
// order is the input position, so the tests can check that equal words keep their order.
struct Word {
    using PartitionType = char;
    static inline std::vector<char> partitionList = [] {
        std::vector<char> list;
        for (char c = 'A'; c <= 'Z'; ++c) list.push_back(c);
        return list;
    }();

    std::string text;
    int order = 0;
    char partition = 'A';
    std::uint32_t left = 0, right = 0, parent = 0;
    bool red = false;

    Word() = default;
    Word(std::string t, int o) : text(std::move(t)), order(o) { extractPartition(); }
    void extractPartition() { partition = text.empty() ? '?' : text[0]; }
    bool operator<(const Word& other) const { return text < other.text; }
};
static_assert(PartitionSortable<Word>);

// ---- test class 2: readings, a double partition, ordered by value then by sensor ----
struct Reading {
    using PartitionType = double;
    static inline std::vector<double> partitionList = {0.0, 10.0, 20.0, 30.0, 40.0, 50.0, 60.0, 70.0, 80.0, 90.0};

    double value = 0;
    int sensor = 0;
    double partition = 0;
    std::uint32_t left = 0, right = 0, parent = 0;
    bool red = false;

    Reading() = default;
    Reading(double v, int s) : value(v), sensor(s) { extractPartition(); }
    void extractPartition() { partition = static_cast<double>(static_cast<int>(value / 10.0)) * 10.0; }
    // primary variable first, the fallback variable when the primary values are equal
    bool operator<(const Reading& other) const {
        if (value != other.value) return value < other.value;
        return sensor < other.sensor;
    }
};
static_assert(PartitionSortable<Reading>);

// ---- test class 3: scores sorted highest first, so the partition list runs from 90 down to 0 ----
struct Score {
    using PartitionType = int;
    static inline std::vector<int> partitionList = {90, 80, 70, 60, 50, 40, 30, 20, 10, 0};

    int points = 0;
    int partition = 0;
    std::uint32_t left = 0, right = 0, parent = 0;
    bool red = false;

    Score() = default;
    explicit Score(int p) : points(p) { extractPartition(); }
    void extractPartition() { partition = points / 10 * 10; }
    bool operator<(const Score& other) const { return points > other.points; }  // descending
};
static_assert(PartitionSortable<Score>);

// ---- test class 4: a character-array partition and 16-bit links ----
struct Code {
    using PartitionType = std::array<char, 2>;
    static inline std::vector<std::array<char, 2>> partitionList = [] {
        std::vector<std::array<char, 2>> list;
        for (char a = 'a'; a <= 'c'; ++a)
            for (char b = 'a'; b <= 'c'; ++b) list.push_back({a, b});
        return list;
    }();

    std::string text;
    std::array<char, 2> partition{};
    std::uint16_t left = 0, right = 0, parent = 0;
    bool red = false;

    Code() = default;
    explicit Code(std::string t) : text(std::move(t)) { extractPartition(); }
    void extractPartition() { partition = {text[0], text[1]}; }
    bool operator<(const Code& other) const { return text < other.text; }
};
static_assert(PartitionSortable<Code>);

// ---- test class 5: the partition rules can change; the list and the function change together ----
struct Switchable {
    using PartitionType = std::string;
    static inline std::vector<std::string> partitionList;
    static inline bool twoLetters = false;

    static void useOneLetter() {
        twoLetters = false;
        partitionList.clear();
        for (char a = 'a'; a <= 'e'; ++a) partitionList.push_back(std::string(1, a));
    }
    static void useTwoLetters() {
        twoLetters = true;
        partitionList.clear();
        for (char a = 'a'; a <= 'e'; ++a)
            for (char b = 'a'; b <= 'e'; ++b) partitionList.push_back(std::string{a, b});
    }

    std::string text;
    std::string partition;
    std::uint32_t left = 0, right = 0, parent = 0;
    bool red = false;

    Switchable() = default;
    explicit Switchable(std::string t) : text(std::move(t)) { extractPartition(); }
    void extractPartition() { partition = text.substr(0, twoLetters ? 2 : 1); }
    bool operator<(const Switchable& other) const { return text < other.text; }
};
static_assert(PartitionSortable<Switchable>);

// ---- things that must not satisfy the concept ----
struct NoList {
    using PartitionType = int;
    int partition = 0;
    std::uint32_t left = 0, right = 0, parent = 0;
    bool red = false;
    void extractPartition() {}
    bool operator<(const NoList&) const { return false; }
};
struct NoExtract {
    using PartitionType = int;
    static inline std::vector<int> partitionList;
    int partition = 0;
    std::uint32_t left = 0, right = 0, parent = 0;
    bool red = false;
    bool operator<(const NoExtract&) const { return false; }
};
struct UnhashablePartition {
    using PartitionType = std::vector<int>;
    static inline std::vector<std::vector<int>> partitionList;
    std::vector<int> partition;
    std::uint32_t left = 0, right = 0, parent = 0;
    bool red = false;
    void extractPartition() {}
    bool operator<(const UnhashablePartition&) const { return false; }
};
static_assert(!PartitionSortable<NoList>);
static_assert(!PartitionSortable<NoExtract>);
static_assert(!PartitionSortable<UnhashablePartition>);
static_assert(!PartitionSortable<int>);

static std::string randomWord(std::mt19937& rng, int letters) {
    std::string word;
    const std::size_t length = 1 + rng() % 5;
    for (std::size_t i = 0; i < length; ++i) word += static_cast<char>('A' + rng() % static_cast<unsigned>(letters));
    return word;
}

static bool sameAsStableSort(const std::vector<Word>& input, const std::vector<Word>& output) {
    std::vector<Word> expected = input;
    std::stable_sort(expected.begin(), expected.end());
    if (expected.size() != output.size()) return false;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (expected[i].text != output[i].text || expected[i].order != output[i].order) return false;
    }
    return true;
}

TEST(psort_sorts_random_words_exactly_like_a_stable_sort) {
    PartitionSort<Word> sorter;
    for (int letters : {2, 26}) {  // few letters means many equal words and crowded partitions
        std::mt19937 rng(static_cast<unsigned>(letters));
        std::vector<Word> input;
        for (int i = 0; i < 20000; ++i) input.emplace_back(randomWord(rng, letters), i);
        CHECK(sameAsStableSort(input, sorter.sort(input)));
    }
}

TEST(psort_handles_empty_one_and_already_sorted_input) {
    PartitionSort<Word> sorter;
    CHECK(sorter.sort({}).empty());
    CHECK_EQ(sorter.sort({Word("Q", 0)}).size(), std::size_t(1));

    std::vector<Word> ascending, descending;
    for (int i = 0; i < 1000; ++i) {
        std::string text = std::string(1, static_cast<char>('A' + i % 26)) + std::to_string(1000 + i);
        ascending.emplace_back(text, i);
    }
    std::sort(ascending.begin(), ascending.end());
    descending = ascending;
    std::reverse(descending.begin(), descending.end());
    CHECK(sameAsStableSort(ascending, sorter.sort(ascending)));
    CHECK(sameAsStableSort(descending, sorter.sort(descending)));
}

TEST(psort_everything_in_one_partition_still_sorts_correctly) {
    PartitionSort<Word> sorter;
    std::mt19937 rng(3);
    std::vector<Word> input;
    for (int i = 0; i < 5000; ++i) input.emplace_back("A" + randomWord(rng, 26), i);
    CHECK(sameAsStableSort(input, sorter.sort(input)));
}

TEST(psort_keeps_equal_items_in_input_order) {
    PartitionSort<Word> sorter;
    std::vector<Word> input;
    for (int i = 0; i < 600; ++i) input.emplace_back(i % 2 == 0 ? "MM" : "MN", i);
    const std::vector<Word> output = sorter.sort(input);
    int lastEven = -2, lastOdd = -1;
    for (const Word& word : output) {
        int& last = word.text == "MM" ? lastEven : lastOdd;
        CHECK(word.order > last);
        last = word.order;
    }
}

TEST(psort_can_be_used_again_and_leaves_nothing_behind) {
    PartitionSort<Word> sorter;
    for (int round = 0; round < 3; ++round) {
        std::mt19937 rng(static_cast<unsigned>(round));
        std::vector<Word> input;
        const int count = round == 1 ? 10 : 3000;
        for (int i = 0; i < count; ++i) input.emplace_back(randomWord(rng, 26), i);
        const std::vector<Word> output = sorter.sort(input);
        CHECK_EQ(output.size(), input.size());
        CHECK(sameAsStableSort(input, output));
    }
}

TEST(psort_unknown_partition_throws_and_the_sorter_still_works) {
    PartitionSort<Word> sorter;
    std::vector<Word> input;
    for (int i = 0; i < 100; ++i) input.emplace_back(std::string(1, static_cast<char>('A' + i % 26)) + "x", i);
    input.emplace_back("9lives", 100);  // '9' is not in the list
    input.emplace_back("Zebra", 101);
    bool threw = false;
    try {
        sorter.sort(input);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);

    // the failed sort must not leave items in the trees to appear in the next result
    std::vector<Word> next;
    for (int i = 0; i < 50; ++i) next.emplace_back(std::string(1, static_cast<char>('A' + i % 26)) + "y", i);
    const std::vector<Word> output = sorter.sort(next);
    CHECK_EQ(output.size(), std::size_t(50));
    CHECK(sameAsStableSort(next, output));
}

TEST(psort_a_repeated_partition_in_the_list_is_rejected_at_setup) {
    const std::vector<char> saved = Word::partitionList;
    Word::partitionList.push_back('A');
    bool threw = false;
    try {
        PartitionSort<Word> sorter;
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
    Word::partitionList = saved;
}

TEST(psort_double_partitions_with_a_fallback_variable) {
    PartitionSort<Reading> sorter;
    std::mt19937 rng(11);
    std::vector<Reading> input;
    for (int i = 0; i < 5000; ++i) {
        // values on a coarse grid so many readings tie on the primary variable and the sensor decides
        input.emplace_back(static_cast<double>(rng() % 200) / 2.0, static_cast<int>(rng() % 50));
    }
    input.emplace_back(0.0, 1);
    input.emplace_back(-0.0, 0);  // negative zero is the partition 0.0 and sorts equal to 0.0 on value
    std::vector<Reading> expected = input;
    std::stable_sort(expected.begin(), expected.end());
    const std::vector<Reading> output = sorter.sort(input);
    CHECK_EQ(output.size(), expected.size());
    for (std::size_t i = 0; i < output.size() && i < expected.size(); ++i) {
        if (output[i].value != expected[i].value || output[i].sensor != expected[i].sensor) {
            CHECK(false);
            break;
        }
    }
}

TEST(psort_a_descending_order_works_when_the_list_runs_the_same_way) {
    PartitionSort<Score> sorter;
    std::mt19937 rng(2);
    std::vector<Score> input;
    for (int i = 0; i < 3000; ++i) input.emplace_back(static_cast<int>(rng() % 100));
    const std::vector<Score> output = sorter.sort(input);
    CHECK_EQ(output.size(), input.size());
    for (std::size_t i = 1; i < output.size(); ++i) CHECK(output[i - 1].points >= output[i].points);
}

TEST(psort_character_array_partitions_and_small_links) {
    PartitionSort<Code> sorter;
    std::mt19937 rng(4);
    std::vector<Code> input;
    for (int i = 0; i < 4000; ++i) {
        std::string text;
        for (int j = 0; j < 4; ++j) text += static_cast<char>('a' + rng() % 3);
        input.emplace_back(text);
    }
    std::vector<Code> expected = input;
    std::stable_sort(expected.begin(), expected.end());
    const std::vector<Code> output = sorter.sort(input);
    CHECK_EQ(output.size(), expected.size());
    for (std::size_t i = 0; i < output.size() && i < expected.size(); ++i) CHECK_EQ(output[i].text, expected[i].text);
}

// The experiment pattern: change the extraction rules and the list, run the extraction again
// over the same data, and build again. The result must not change, only the speed.
TEST(psort_changing_the_partition_rules_gives_the_same_result) {
    std::mt19937 rng(9);
    std::vector<std::string> texts;
    for (int i = 0; i < 4000; ++i) {
        std::string text;
        for (int j = 0; j < 4; ++j) text += static_cast<char>('a' + rng() % 5);
        texts.push_back(text);
    }
    std::vector<std::string> expected = texts;
    std::sort(expected.begin(), expected.end());

    auto run = [&texts]() {
        std::vector<Switchable> items;
        for (const std::string& text : texts) items.emplace_back(text);
        PartitionSort<Switchable> sorter;
        std::vector<std::string> result;
        for (const Switchable& item : sorter.sort(items)) result.push_back(item.text);
        return result;
    };
    Switchable::useOneLetter();
    CHECK(run() == expected);
    Switchable::useTwoLetters();
    CHECK(run() == expected);
}

TEST(psort_a_stale_setup_is_reported_instead_of_losing_items) {
    Switchable::useTwoLetters();
    PartitionSort<Switchable> sorter;  // built for the two-letter list
    Switchable::useOneLetter();        // rules changed, but build() was not called again
    std::vector<Switchable> items;
    for (const char* text : {"abcd", "bcde", "cdea", "dabc"}) items.emplace_back(text);
    // each item's partition is now one letter, which is not in the built map: reported
    bool reported = false;
    try {
        sorter.sort(items);
    } catch (const std::exception&) {
        reported = true;
    }
    CHECK(reported);

    // the other direction: the map still has trees the list no longer names
    Switchable::useTwoLetters();
    PartitionSort<Switchable> second;
    Switchable::useOneLetter();
    std::vector<Switchable> twoLetterItems;
    for (const char* text : {"abcd", "bcde"}) {
        Switchable item(text);
        item.partition = std::string(text, 2);  // still holding a partition from the old rules
        twoLetterItems.push_back(item);
    }
    bool reportedAgain = false;
    try {
        second.sort(twoLetterItems);
    } catch (const std::logic_error&) {
        reportedAgain = true;
    }
    CHECK(reportedAgain);

    // a partition removed from the list while items still carry it: they would never be read out
    Switchable::useTwoLetters();
    PartitionSort<Switchable> third;
    Switchable::partitionList.erase(std::find(Switchable::partitionList.begin(), Switchable::partitionList.end(), "ab"));
    std::vector<Switchable> items3;
    for (const char* text : {"abcd", "bcde", "cdea"}) items3.emplace_back(text);
    bool reportedThird = false;
    try {
        third.sort(items3);
    } catch (const std::logic_error&) {
        reportedThird = true;
    }
    CHECK(reportedThird);

    // after the error nothing is left in the trees: once the list is restored the sorter is correct
    Switchable::useTwoLetters();
    std::vector<Switchable> again;
    for (const char* text : {"cdea", "abcd", "bcde"}) again.emplace_back(text);
    const std::vector<Switchable> result = third.sort(again);
    CHECK_EQ(result.size(), std::size_t(3));
    CHECK_EQ(result.front().text, std::string("abcd"));
    Switchable::useOneLetter();
}

// ---- course implements the interface ----

TEST(course_partition_list_is_every_pair_of_capital_letters_in_order) {
    static_assert(PartitionSortable<Course>);
    const std::vector<std::string>& list = Course::partitionList;
    CHECK_EQ(list.size(), std::size_t(676));
    CHECK_EQ(list.front(), std::string("AA"));
    CHECK_EQ(list.back(), std::string("ZZ"));
    CHECK(std::is_sorted(list.begin(), list.end()));
    CHECK(std::adjacent_find(list.begin(), list.end()) == list.end());  // no repeats
}

TEST(course_extracts_its_partition_when_it_is_created) {
    CHECK_EQ(Course("CSCI200", "x").partition, std::string("CS"));
    CHECK_EQ(Course("MATH101", "x").partition, std::string("MA"));
    CHECK_EQ(Course("A", "x").partition, std::string("A"));  // too short: not in the list
    CHECK_EQ(Course("", "x").partition, std::string(""));
    Course course("CSCI200", "x");
    course.partition = "ZZ";
    course.extractPartition();
    CHECK_EQ(course.partition, std::string("CS"));
}

TEST(course_comparison_ignores_the_links_and_the_partition) {
    Course a("CSCI200", "x"), b("CSCI200", "y");
    b.left = 7;
    b.red = true;
    b.partition = "ZZ";
    CHECK(a == b);
    CHECK(!(a < b) && !(b < a));
}

TEST(psort_sorts_courses_by_course_number) {
    PartitionSort<Course> sorter;
    std::mt19937 rng(21);
    std::vector<Course> input;
    std::vector<std::string> numbers;
    for (int i = 0; i < 5000; ++i) {
        std::string number;
        for (int j = 0; j < 4; ++j) number += static_cast<char>('A' + rng() % 26);
        for (int j = 0; j < 3; ++j) number += static_cast<char>('0' + rng() % 10);
        input.emplace_back(number, "name");
        numbers.push_back(number);
    }
    std::sort(numbers.begin(), numbers.end());
    const std::vector<Course> output = sorter.sort(input);
    CHECK_EQ(output.size(), numbers.size());
    for (std::size_t i = 0; i < output.size() && i < numbers.size(); ++i) {
        CHECK_EQ(output[i].getCourseNumber(), numbers[i]);
    }
}
