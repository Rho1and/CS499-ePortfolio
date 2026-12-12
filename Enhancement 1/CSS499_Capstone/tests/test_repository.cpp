#include <algorithm>
#include <map>

#include "abcu/InMemoryCourseRepository.h"
#include "test_framework.h"

using namespace abcu;

// A second, completely different implementation of the interface (a std::map).
// The same contract tests below run against both, which is what shows the
// interface is a real boundary and not just a header the one class happens to match.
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
    repo.insert(Course("CSCI100", "Old"));
    CHECK(repo.update(Course("CSCI100", "New", {"MATH101"})));
    CHECK_EQ(repo.find("CSCI100")->getCourseName(), std::string("New"));
    CHECK(!repo.update(Course("CSCI555", "Nope")));
    CHECK(repo.remove("CSCI100"));
    CHECK(!repo.remove("CSCI100"));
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
    }

CONTRACT_TEST(contractInsertFindAndOrder)
CONTRACT_TEST(contractDuplicateInsertIsRejectedAndChangesNothing)
CONTRACT_TEST(contractUpdateAndRemove)
CONTRACT_TEST(contractFindDependents)
CONTRACT_TEST(contractReplaceAllReplacesEverything)
CONTRACT_TEST(contractReplaceAllIsAtomic)
