#include <algorithm>
#include <cstdio>
#include <map>
#include <random>
#include <set>

#include "abcu/InMemoryCourseRepository.h"
#include "abcu/SqliteCourseRepository.h"
#include "test_framework.h"

using namespace abcu;

// A completely different implementation of the interface (a std::map). The same contract
// tests below run against it, the in-memory repository, and the SQLite repository, which is
// what shows the interface is a real boundary and not just a header one class happens to match.
class MapCourseRepository : public CourseRepository {
public:
    bool insert(const Course& course) override {
        return courses_.emplace(course.getCourseNumber(), course).second;
    }
    bool update(const Course& course) override {
        auto it = courses_.find(course.getCourseNumber());
        if (it == courses_.end()) return false;
        it->second = course;
        return true;
    }
    bool remove(const std::string& number) override { return courses_.erase(number) > 0; }
    std::optional<Course> find(const std::string& number) const override {
        auto it = courses_.find(number);
        if (it == courses_.end()) return std::nullopt;
        return it->second;
    }
    std::vector<Course> listAll() const override {
        std::vector<Course> all;
        for (const auto& pair : courses_) all.push_back(pair.second);
        return all;
    }
    std::vector<std::string> findDependents(const std::string& number) const override {
        std::vector<std::string> result;
        for (const auto& pair : courses_) {
            const auto& p = pair.second.getPrerequisites();
            if (std::find(p.begin(), p.end(), number) != p.end()) result.push_back(pair.first);
        }
        return result;
    }
    std::optional<std::vector<std::string>> prerequisiteChain(const std::string& number) const override {
        auto root = courses_.find(number);
        if (root == courses_.end()) return std::nullopt;
        std::set<std::string> found;
        std::vector<std::string> pending = root->second.getPrerequisites();
        while (!pending.empty()) {
            const std::string current = pending.back();
            pending.pop_back();
            if (current == number || !found.insert(current).second) continue;
            auto it = courses_.find(current);
            if (it == courses_.end()) continue;
            for (const std::string& next : it->second.getPrerequisites()) pending.push_back(next);
        }
        return std::vector<std::string>(found.begin(), found.end());
    }
    bool replaceAll(const std::vector<Course>& courses) override {
        std::map<std::string, Course> next;
        for (const Course& c : courses) {
            if (!next.emplace(c.getCourseNumber(), c).second) return false;
        }
        courses_ = std::move(next);
        return true;
    }
    std::size_t size() const override { return courses_.size(); }

private:
    std::map<std::string, Course> courses_;
};

static std::vector<std::string> numbersOf(const std::vector<Course>& courses) {
    std::vector<std::string> numbers;
    for (const Course& c : courses) numbers.push_back(c.getCourseNumber());
    return numbers;
}

static void contractInsertFindAndOrder(CourseRepository& repo) {
    CHECK(repo.insert(Course("CSCI300", "C")));
    CHECK(repo.insert(Course("CSCI100", "A")));
    CHECK(repo.insert(Course("CSCI200", "B")));
    CHECK_EQ(repo.size(), std::size_t(3));
    CHECK(numbersOf(repo.listAll()) == (std::vector<std::string>{"CSCI100", "CSCI200", "CSCI300"}));
    CHECK(repo.find("CSCI200").has_value());
    CHECK_EQ(repo.find("CSCI200")->getCourseName(), std::string("B"));
    CHECK(!repo.find("CSCI999").has_value());
}

static void contractDuplicateInsertIsRejectedAndChangesNothing(CourseRepository& repo) {
    CHECK(repo.insert(Course("CSCI100", "Original")));
    CHECK(!repo.insert(Course("CSCI100", "Imposter")));
    CHECK_EQ(repo.size(), std::size_t(1));
    CHECK_EQ(repo.find("CSCI100")->getCourseName(), std::string("Original"));
}

static void contractUpdateAndRemove(CourseRepository& repo) {
    repo.insert(Course("MATH101", "Calculus"));
    repo.insert(Course("CSCI100", "Old"));
    CHECK(repo.update(Course("CSCI100", "New", {"MATH101"})));
    CHECK_EQ(repo.find("CSCI100")->getCourseName(), std::string("New"));
    CHECK_EQ(repo.find("CSCI100")->getPrerequisites().size(), std::size_t(1));
    CHECK(!repo.update(Course("CSCI555", "Nope")));
    CHECK(repo.remove("CSCI100"));
    CHECK(!repo.remove("CSCI100"));
    CHECK(repo.remove("MATH101"));
    CHECK_EQ(repo.size(), std::size_t(0));
}

static void contractFindDependents(CourseRepository& repo) {
    repo.insert(Course("CSCI100", "A"));
    repo.insert(Course("CSCI200", "B", {"CSCI100"}));
    repo.insert(Course("CSCI300", "C", {"CSCI100", "CSCI200"}));
    CHECK((repo.findDependents("CSCI100") == std::vector<std::string>{"CSCI200", "CSCI300"}));
    CHECK((repo.findDependents("CSCI200") == std::vector<std::string>{"CSCI300"}));
    CHECK(repo.findDependents("CSCI300").empty());
}

static void contractPrerequisiteChain(CourseRepository& repo) {
    repo.insert(Course("MATH101", "M"));
    repo.insert(Course("CSCI100", "A"));
    repo.insert(Course("CSCI200", "B", {"CSCI100"}));
    repo.insert(Course("CSCI300", "C", {"CSCI200", "MATH101"}));
    repo.insert(Course("CSCI400", "D", {"CSCI300", "CSCI200"}));  // CSCI200 is reached by two paths
    const auto chain = repo.prerequisiteChain("CSCI400");
    CHECK(chain.has_value());
    CHECK((*chain == std::vector<std::string>{"CSCI100", "CSCI200", "CSCI300", "MATH101"}));
    CHECK(repo.prerequisiteChain("CSCI100").has_value());
    CHECK(repo.prerequisiteChain("CSCI100")->empty());
    CHECK(!repo.prerequisiteChain("CSCI999").has_value());
}

static void contractReplaceAllReplacesEverything(CourseRepository& repo) {
    repo.insert(Course("OLDD100", "Old"));
    CHECK(repo.replaceAll({Course("CSCI200", "B"), Course("CSCI100", "A")}));
    CHECK(numbersOf(repo.listAll()) == (std::vector<std::string>{"CSCI100", "CSCI200"}));
    CHECK(!repo.find("OLDD100").has_value());
}

// A rejected batch must leave the previous catalog exactly as it was.
static void contractReplaceAllIsAtomic(CourseRepository& repo) {
    repo.insert(Course("KEEP100", "Keep me"));
    CHECK(!repo.replaceAll({Course("CSCI100", "A"), Course("CSCI100", "Duplicate")}));
    CHECK_EQ(repo.size(), std::size_t(1));
    CHECK(repo.find("KEEP100").has_value());
}

#define CONTRACT_TEST(contract)                                  \
    TEST(inmemory_##contract) {                                  \
        InMemoryCourseRepository repo;                           \
        contract(repo);                                          \
    }                                                            \
    TEST(map_##contract) {                                       \
        MapCourseRepository repo;                                \
        contract(repo);                                          \
    }                                                            \
    TEST(sqlite_##contract) {                                    \
        SqliteCourseRepository repo(":memory:");                 \
        contract(repo);                                          \
    }

CONTRACT_TEST(contractInsertFindAndOrder)
CONTRACT_TEST(contractDuplicateInsertIsRejectedAndChangesNothing)
CONTRACT_TEST(contractUpdateAndRemove)
CONTRACT_TEST(contractFindDependents)
CONTRACT_TEST(contractPrerequisiteChain)
CONTRACT_TEST(contractReplaceAllReplacesEverything)
CONTRACT_TEST(contractReplaceAllIsAtomic)

// ---- InMemoryCourseRepository: a hash table that sorts with PartitionSort on request ----

static std::string randomCourseNumber(std::mt19937_64& rng, std::size_t departments) {
    static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    std::string number;
    for (int i = 0; i < 4; ++i) number += letters[rng() % departments];  // a small departments value makes numbers share leading letters
    for (int i = 0; i < 3; ++i) number += static_cast<char>('0' + rng() % 10);
    return number;
}

// The repository must behave exactly like a std::map under random operations, and every
// sorted list it produces must match the map's order
TEST(inmemory_matches_a_std_map_under_random_operations) {
    for (std::size_t departments : {std::size_t(2), std::size_t(3), std::size_t(26)}) {
        std::mt19937_64 rng(departments);
        InMemoryCourseRepository repo;
        std::map<std::string, std::string> model;
        for (int step = 0; step < 4000; ++step) {
            const std::string number = randomCourseNumber(rng, departments);
            const unsigned choice = static_cast<unsigned>(rng() % 100);
            if (choice < 55) {
                CHECK_EQ(repo.insert(Course(number, "n" + std::to_string(step))),
                         model.emplace(number, "n" + std::to_string(step)).second);
            } else if (choice < 80) {
                CHECK_EQ(repo.remove(number), model.erase(number) > 0);
            } else if (choice < 90) {
                const bool present = model.count(number) > 0;
                CHECK_EQ(repo.update(Course(number, "u" + std::to_string(step))), present);
                if (present) model[number] = "u" + std::to_string(step);
            } else {
                const auto found = repo.find(number);
                CHECK_EQ(found.has_value(), model.count(number) > 0);
                if (found && model.count(number)) CHECK_EQ(found->getCourseName(), model[number]);
            }
            if (step % 500 == 499) {  // sort part-way through as well, to show the sorter is reusable
                CHECK_EQ(repo.listAll().size(), model.size());
            }
        }
        CHECK_EQ(repo.size(), model.size());
        const std::vector<Course> all = repo.listAll();
        CHECK_EQ(all.size(), model.size());
        auto expected = model.begin();
        for (const Course& course : all) {
            if (expected == model.end() || course.getCourseNumber() != expected->first ||
                course.getCourseName() != expected->second) {
                CHECK(false);
                break;
            }
            ++expected;
        }
    }
}

// A course number that does not start with two capital letters has no partition, so it could
// not be sorted; the repository refuses it instead of failing later in listAll
TEST(inmemory_rejects_courses_that_have_no_partition) {
    InMemoryCourseRepository repo;
    CHECK(repo.insert(Course("CSCI200", "ok")));
    for (const char* number : {"", "A", "9", "csci100", "C1", "~~~", "c:"}) {
        CHECK(!repo.insert(Course(number, "x")));
    }
    CHECK_EQ(repo.size(), std::size_t(1));
    CHECK(!repo.replaceAll({Course("CSCI100", "fine"), Course("bad", "no partition")}));
    CHECK_EQ(repo.size(), std::size_t(1));
    CHECK(repo.find("CSCI200").has_value());
    CHECK_EQ(repo.listAll().size(), std::size_t(1));
}

TEST(inmemory_replace_all_keeps_the_old_catalog_when_the_batch_is_rejected) {
    InMemoryCourseRepository repo;
    std::mt19937_64 rng(8);
    std::vector<Course> batch;
    std::set<std::string> seen;
    while (batch.size() < 3000) {
        const std::string number = randomCourseNumber(rng, 26);
        if (seen.insert(number).second) batch.push_back(Course(number, "x"));
    }
    CHECK(repo.replaceAll(batch));
    CHECK_EQ(repo.size(), std::size_t(3000));
    const std::vector<Course> sorted = repo.listAll();
    CHECK(std::is_sorted(sorted.begin(), sorted.end()));

    std::vector<Course> bad = batch;
    bad.push_back(batch.front());
    CHECK(!repo.replaceAll(bad));
    CHECK_EQ(repo.size(), std::size_t(3000));
    CHECK_EQ(repo.listAll().size(), std::size_t(3000));
}

// Courses that all start with the same letters share one partition; the order is still right
TEST(inmemory_courses_in_a_single_partition_are_sorted_correctly) {
    InMemoryCourseRepository repo;
    for (int i = 999; i >= 0; --i) {
        char buffer[16];
        std::snprintf(buffer, sizeof buffer, "CSCI%03d", i);
        CHECK(repo.insert(Course(buffer, "x")));
    }
    const std::vector<Course> all = repo.listAll();
    CHECK_EQ(all.size(), std::size_t(1000));
    CHECK_EQ(all.front().getCourseNumber(), std::string("CSCI000"));
    CHECK_EQ(all.back().getCourseNumber(), std::string("CSCI999"));
    CHECK(std::is_sorted(all.begin(), all.end()));
}

TEST(inmemory_find_dependents_comes_back_in_order) {
    InMemoryCourseRepository repo;
    for (const char* number : {"MATH300", "CSCI400", "ARTS100", "CSCI200"}) {
        repo.insert(Course(number, "x", {"CSCI100"}));
    }
    CHECK((repo.findDependents("CSCI100") ==
           std::vector<std::string>{"ARTS100", "CSCI200", "CSCI400", "MATH300"}));
}
