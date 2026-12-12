/*
 * Program: abcu_bench
 * -------------------
 * Compares PartitionSort with std::sort, and 2-letter partitions with 4-letter partitions.
 *
 * Every data set is made of valid course numbers (four capital letters then three digits).
 * The same numbers are sorted by:
 *  - std::sort on records (the class PartitionSort sorts, with its links and partition)
 *  - PartitionSort with a 2-letter partition list (676 partitions)
 *  - PartitionSort with a 4-letter partition list (456,976 partitions)
 *
 * PartitionSort does its work up front, so the cost is split into parts:
 *  - extract: running extractPartition on every record (done when a record is created or
 *    when the partition rules change)
 *  - build: creating the map and one empty tree per partition (done once per list)
 *  - first sort: the first sort after build, which also grows the trees' memory
 *  - sort: the median of repeated sorts, reusing the trees (the steady state)
 * "total" is extract + build + sort, which is what one sort costs if nothing was prepared.
 * The output of every method is checked against std::sort.
 *
 * Usage: abcu_bench [--quick] [--csv path]
 */
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "abcu/Course.h"
#include "abcu/InMemoryCourseRepository.h"
#include "abcu/PartitionSort.h"

using namespace abcu;
using Clock = std::chrono::steady_clock;

namespace {

double millisecondsSince(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

double median(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

// Counts operator< calls while a counter is attached (it is null during timing)
inline std::uint64_t* g_comparisons = nullptr;

// A record keyed by course number whose partition is the first Letters characters.
// Only the benchmark uses the template; it lets one program hold both partition lists at once.
template <std::size_t Letters>
struct LetterRecord {
    using PartitionType = std::string;
    static inline std::vector<std::string> partitionList = [] {
        std::vector<std::string> list(1);
        for (std::size_t length = 0; length < Letters; ++length) {
            std::vector<std::string> next;
            next.reserve(list.size() * 26);
            for (const std::string& prefix : list) {
                for (char c = 'A'; c <= 'Z'; ++c) next.push_back(prefix + c);
            }
            list = std::move(next);
        }
        return list;
    }();

    std::string number;
    std::string partition;
    std::uint32_t left = 0;
    std::uint32_t right = 0;
    std::uint32_t parent = 0;
    bool red = false;

    LetterRecord() = default;
    explicit LetterRecord(std::string n) : number(std::move(n)) { extractPartition(); }
    void extractPartition() { partition = number.substr(0, Letters); }
    bool operator<(const LetterRecord& other) const {
        if (g_comparisons) ++*g_comparisons;
        return number < other.number;
    }
};
using TwoLetter = LetterRecord<2>;
using FourLetter = LetterRecord<4>;
static_assert(PartitionSortable<TwoLetter>);
static_assert(PartitionSortable<FourLetter>);

struct Row {
    std::string dataset;
    std::size_t n = 0;
    std::string method;
    std::size_t partitions = 0;
    double extractMs = -1, buildMs = -1, firstSortMs = -1, sortMs = 0, totalMs = 0;
    double comparisonsPerKey = 0;
    std::size_t used = 0, largest = 0;
};

// n distinct course numbers, four random letters then three random digits
std::vector<std::string> makeUniformNumbers(std::size_t n, std::uint64_t seed) {
    std::mt19937_64 rng(seed);
    std::unordered_set<std::string> seen;
    std::vector<std::string> numbers;
    numbers.reserve(n);
    while (numbers.size() < n) {
        std::string number(7, 'A');
        for (std::size_t i = 0; i < 4; ++i) number[i] = static_cast<char>('A' + rng() % 26);
        for (std::size_t i = 4; i < 7; ++i) number[i] = static_cast<char>('0' + rng() % 10);
        if (seen.insert(number).second) numbers.push_back(std::move(number));
    }
    return numbers;
}

// The adversarial catalog: every number starts with "CS" (at most 676,000 distinct numbers exist)
std::vector<std::string> makeSharedPrefixNumbers(std::size_t n, std::uint64_t seed) {
    std::mt19937_64 rng(seed);
    std::unordered_set<std::string> seen;
    std::vector<std::string> numbers;
    numbers.reserve(n);
    while (numbers.size() < n) {
        std::string number = "CS";
        number += static_cast<char>('A' + rng() % 26);
        number += static_cast<char>('A' + rng() % 26);
        for (std::size_t i = 0; i < 3; ++i) number += static_cast<char>('0' + rng() % 10);
        if (seen.insert(number).second) numbers.push_back(std::move(number));
    }
    return numbers;
}

template <typename Record>
std::vector<Record> makeRecords(const std::vector<std::string>& numbers) {
    std::vector<Record> records;
    records.reserve(numbers.size());
    for (const std::string& number : numbers) records.emplace_back(number);
    return records;
}

template <typename Record>
bool matches(const std::vector<Record>& records, const std::vector<std::string>& expected) {
    if (records.size() != expected.size()) return false;
    for (std::size_t i = 0; i < records.size(); ++i) {
        if (records[i].number != expected[i]) return false;
    }
    return true;
}

// How the records spread over their partitions
template <typename Record>
void measureSpread(const std::vector<Record>& records, Row& row) {
    std::unordered_map<std::string, std::size_t> counts;
    for (const Record& record : records) ++counts[record.partition];
    row.used = counts.size();
    for (const auto& entry : counts) row.largest = std::max(row.largest, entry.second);
}

template <typename Record>
Row benchPartitionSort(const std::string& dataset, const char* method, const std::vector<std::string>& numbers,
                       const std::vector<std::string>& expected, int repeats) {
    Row row;
    row.dataset = dataset;
    row.n = numbers.size();
    row.method = method;
    row.partitions = Record::partitionList.size();

    std::vector<Record> records = makeRecords<Record>(numbers);
    measureSpread(records, row);

    // extract: run the extraction rules over every record again
    std::vector<double> extract;
    for (int r = 0; r < repeats; ++r) {
        for (Record& record : records) record.partition.clear();
        const auto start = Clock::now();
        for (Record& record : records) record.extractPartition();
        extract.push_back(millisecondsSince(start));
    }
    row.extractMs = median(extract);

    // build: create the map and one empty tree per partition
    std::vector<double> build;
    for (int r = 0; r < repeats; ++r) {
        const auto start = Clock::now();
        PartitionSort<Record> fresh;
        build.push_back(millisecondsSince(start));
    }
    row.buildMs = median(build);

    // sort: the first sort on a new PartitionSort, then repeated sorts that reuse the trees
    PartitionSort<Record> sorter;
    std::vector<double> sorts;
    for (int r = 0; r < repeats; ++r) {
        std::vector<Record> input = records;
        const auto start = Clock::now();
        std::vector<Record> output = sorter.sort(std::move(input));
        const double elapsed = millisecondsSince(start);
        if (!matches(output, expected)) {
            std::fprintf(stderr, "WRONG OUTPUT from %s\n", method);
            std::exit(1);
        }
        if (r == 0) row.firstSortMs = elapsed;
        sorts.push_back(elapsed);
    }
    row.sortMs = median(sorts);
    row.totalMs = row.extractMs + row.buildMs + row.sortMs;

    // comparisons: one separate counted run
    std::uint64_t comparisons = 0;
    g_comparisons = &comparisons;
    std::vector<Record> output = sorter.sort(std::vector<Record>(records));
    g_comparisons = nullptr;
    row.comparisonsPerKey = static_cast<double>(comparisons) / static_cast<double>(numbers.size());
    return row;
}

Row benchStdSortRecords(const std::string& dataset, const std::vector<std::string>& numbers,
                        const std::vector<std::string>& expected, int repeats) {
    Row row;
    row.dataset = dataset;
    row.n = numbers.size();
    row.method = "std::sort (records)";
    const std::vector<TwoLetter> records = makeRecords<TwoLetter>(numbers);
    std::vector<double> times;
    for (int r = 0; r < repeats; ++r) {
        std::vector<TwoLetter> copy = records;
        const auto start = Clock::now();
        std::sort(copy.begin(), copy.end());
        times.push_back(millisecondsSince(start));
        if (!matches(copy, expected)) {
            std::fprintf(stderr, "WRONG OUTPUT from std::sort on records\n");
            std::exit(1);
        }
    }
    row.sortMs = row.totalMs = median(times);

    std::uint64_t comparisons = 0;
    g_comparisons = &comparisons;
    std::vector<TwoLetter> copy = records;
    std::sort(copy.begin(), copy.end());
    g_comparisons = nullptr;
    row.comparisonsPerKey = static_cast<double>(comparisons) / static_cast<double>(numbers.size());
    return row;
}

void printHeader(const std::string& dataset, std::size_t n) {
    std::printf("\nn = %zu, %s\n", n, dataset.c_str());
    std::printf("%-26s %9s %8s %8s %11s %9s %9s %8s %8s %8s\n", "method", "k", "extract", "build", "first sort", "sort",
                "total", "cmp/key", "used", "largest");
}

void printRow(const Row& row) {
    auto cell = [](double value) {
        char buffer[32];
        if (value < 0) std::snprintf(buffer, sizeof buffer, "-");
        else std::snprintf(buffer, sizeof buffer, "%.1f", value);
        return std::string(buffer);
    };
    std::printf("%-26s %9zu %8s %8s %11s %9.1f %9.1f %8.2f %8zu %8zu\n", row.method.c_str(), row.partitions,
                cell(row.extractMs).c_str(), cell(row.buildMs).c_str(), cell(row.firstSortMs).c_str(), row.sortMs,
                row.totalMs, row.comparisonsPerKey, row.used, row.largest);
    std::fflush(stdout);
}

// ---- loading a catalog ----

// Appends each course, then sorts the whole list again after every insert
double loadByResortingEveryInsert(const std::vector<std::string>& numbers) {
    const auto start = Clock::now();
    std::vector<Course> list;
    for (const std::string& number : numbers) {
        list.emplace_back(number, "Course name");
        std::sort(list.begin(), list.end());
    }
    return millisecondsSince(start);
}

// Keeping the list sorted with a binary search and a shift on every insert
double loadBySortedVectorInsert(const std::vector<std::string>& numbers) {
    const auto start = Clock::now();
    std::vector<Course> list;
    for (const std::string& number : numbers) {
        Course course(number, "Course name");
        list.insert(std::lower_bound(list.begin(), list.end(), course), std::move(course));
    }
    return millisecondsSince(start);
}

// Loads the repository: hash table inserts, then one PartitionSort for the sorted list
double loadIntoRepository(const std::vector<std::string>& numbers, const std::vector<std::string>& expected) {
    const auto start = Clock::now();
    InMemoryCourseRepository repo;
    for (const std::string& number : numbers) repo.insert(Course(number, "Course name"));
    const std::vector<Course> all = repo.listAll();
    const double elapsed = millisecondsSince(start);
    bool ok = all.size() == expected.size();
    for (std::size_t i = 0; ok && i < all.size(); ++i) ok = all[i].getCourseNumber() == expected[i];
    if (!ok) {
        std::fprintf(stderr, "WRONG OUTPUT from the repository\n");
        std::exit(1);
    }
    return elapsed;
}

}  // namespace

int main(int argc, char** argv) {
    bool quick = false;
    std::string csvPath;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--quick") == 0) quick = true;
        else if (std::strcmp(argv[i], "--csv") == 0 && i + 1 < argc) csvPath = argv[++i];
        else {
            std::fprintf(stderr, "usage: abcu_bench [--quick] [--csv path]\n");
            return 2;
        }
    }

#if defined(__VERSION__)
    std::printf("compiler: %s\n", __VERSION__);
#endif
#ifdef NDEBUG
    std::printf("build: release (assertions off)\n");
#else
    std::printf("build: debug or unoptimized; the timings mean little\n");
#endif
    if (std::ifstream cpuinfo{"/proc/cpuinfo"}) {
        std::string line;
        while (std::getline(cpuinfo, line)) {
            if (line.rfind("model name", 0) == 0) {
                std::printf("cpu: %s\n", line.substr(line.find(':') + 2).c_str());
                break;
            }
        }
    }
    std::printf("times are in milliseconds, medians of repeated runs\n");

    const std::vector<std::size_t> sizes = quick ? std::vector<std::size_t>{10000, 100000}
                                                 : std::vector<std::size_t>{10000, 100000, 1000000};
    std::vector<Row> rows;

    struct DataSet {
        const char* name;
        std::vector<std::string> (*make)(std::size_t, std::uint64_t);
        std::size_t maxN;
    };
    const DataSet dataSets[] = {
        {"uniform course numbers", makeUniformNumbers, 1000000},
        {"all numbers start with CS", makeSharedPrefixNumbers, 500000},
    };

    std::printf("\n== Sorted output from n course numbers ==\n");
    std::printf("k is the number of partitions; used and largest describe how the numbers spread over them\n");
    for (const DataSet& set : dataSets) {
        for (std::size_t n : sizes) {
            if (n > set.maxN) continue;
            const int repeats = n >= 1000000 ? 3 : 5;
            const std::vector<std::string> numbers = set.make(n, 1234 + n);
            std::vector<std::string> expected = numbers;
            std::sort(expected.begin(), expected.end());

            printHeader(set.name, n);
            rows.push_back(benchStdSortStrings(set.name, numbers, expected, repeats));
            printRow(rows.back());
            rows.push_back(benchStdSortRecords(set.name, numbers, expected, repeats));
            printRow(rows.back());
            rows.push_back(benchPartitionSort<TwoLetter>(set.name, "PartitionSort (2 letters)", numbers, expected, repeats));
            printRow(rows.back());
            rows.push_back(benchPartitionSort<FourLetter>(set.name, "PartitionSort (4 letters)", numbers, expected, repeats));
            printRow(rows.back());
        }
    }

    std::printf("\n== Loading n courses into the catalog (ms, single run) ==\n");
    std::printf("%-8s %-40s %10s\n", "n", "approach", "total");
    for (std::size_t n : std::vector<std::size_t>{1000, 5000, 20000, 100000, 1000000}) {
        if (quick && n > 100000) continue;
        const std::vector<std::string> numbers = makeUniformNumbers(n, 99 + n);
        std::vector<std::string> expected = numbers;
        std::sort(expected.begin(), expected.end());
        auto report = [&](const char* approach, double ms) {
            std::printf("%-8zu %-40s %10.1f\n", n, approach, ms);
            std::fflush(stdout);
            Row row;
            row.dataset = "loading";
            row.n = n;
            row.method = approach;
            row.sortMs = row.totalMs = ms;
            rows.push_back(row);
        };
        if (n <= 5000) report("sort the list after every insert", loadByResortingEveryInsert(numbers));
        if (n <= 100000) report("sorted vector (binary search and shift)", loadBySortedVectorInsert(numbers));
        report("repository (hash inserts then one sort)", loadIntoRepository(numbers, expected));
    }

    if (!csvPath.empty()) {
        std::ofstream csv(csvPath);
        auto field = [](const std::string& text) {
            return text.find(',') == std::string::npos ? text : "\"" + text + "\"";
        };
        csv << "dataset,n,method,partitions,extract_ms,build_ms,first_sort_ms,sort_ms,total_ms,"
               "comparisons_per_key,partitions_used,largest_partition\n";
        for (const Row& row : rows) {
            csv << field(row.dataset) << ',' << row.n << ',' << field(row.method) << ',' << row.partitions << ',' << row.extractMs << ','
                << row.buildMs << ',' << row.firstSortMs << ',' << row.sortMs << ',' << row.totalMs << ','
                << row.comparisonsPerKey << ',' << row.used << ',' << row.largest << '\n';
        }
        std::printf("\nwrote %s\n", csvPath.c_str());
    }
    return 0;
}
