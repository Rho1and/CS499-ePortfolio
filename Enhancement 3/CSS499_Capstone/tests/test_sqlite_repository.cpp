#include <sqlite3.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>

#include "abcu/CatalogService.h"
#include "abcu/InMemoryCourseRepository.h"
#include "abcu/Menu.h"
#include "abcu/SqliteCourseRepository.h"
#include "test_framework.h"

using namespace abcu;

namespace {

// A database file in the system temp directory that is deleted when the object goes away
class TempDatabase {
public:
    TempDatabase() {
        static int counter = 0;
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = (std::filesystem::temp_directory_path() /
                 ("abcu_test_" + std::to_string(stamp) + "_" + std::to_string(++counter) + ".db")).string();
        removeFiles();
    }
    ~TempDatabase() { removeFiles(); }
    TempDatabase(const TempDatabase&) = delete;
    TempDatabase& operator=(const TempDatabase&) = delete;
    const std::string& path() const { return path_; }

private:
    void removeFiles() {
        std::error_code ignored;
        std::filesystem::remove(path_, ignored);
        std::filesystem::remove(path_ + "-journal", ignored);
    }
    std::string path_;
};

// A second, separate connection to the same file, used to look at the database and to write
// to it directly, the way any other program could
class RawConnection {
public:
    explicit RawConnection(const std::string& path) {
        sqlite3_open(path.c_str(), &db_);
        sqlite3_busy_timeout(db_, 0);
        sqlite3_exec(db_, "PRAGMA foreign_keys = ON", nullptr, nullptr, nullptr);
    }
    ~RawConnection() { sqlite3_close(db_); }
    RawConnection(const RawConnection&) = delete;
    RawConnection& operator=(const RawConnection&) = delete;

    // Runs the SQL and returns the result code
    int run(const char* sql) { return sqlite3_exec(db_, sql, nullptr, nullptr, nullptr); }

    // True if the SQL was rejected by a constraint
    bool rejected(const char* sql) { return (run(sql) & 0xff) == SQLITE_CONSTRAINT; }

    // Returns the first column of the first row as text, or an empty string
    std::string first(const char* sql) {
        sqlite3_stmt* statement = nullptr;
        std::string value;
        if (sqlite3_prepare_v2(db_, sql, -1, &statement, nullptr) == SQLITE_OK && sqlite3_step(statement) == SQLITE_ROW) {
            const unsigned char* text = sqlite3_column_text(statement, 0);
            if (text) value = reinterpret_cast<const char*>(text);
        }
        sqlite3_finalize(statement);
        return value;
    }

    // Returns the plan SQLite chose for a query, all lines joined
    std::string plan(const std::string& query) {
        sqlite3_stmt* statement = nullptr;
        std::string text;
        if (sqlite3_prepare_v2(db_, ("EXPLAIN QUERY PLAN " + query).c_str(), -1, &statement, nullptr) == SQLITE_OK) {
            while (sqlite3_step(statement) == SQLITE_ROW) {
                text += reinterpret_cast<const char*>(sqlite3_column_text(statement, 3));
                text += "\n";
            }
        }
        sqlite3_finalize(statement);
        return text;
    }

private:
    sqlite3* db_ = nullptr;
};

template <typename Action>
bool throwsRepositoryError(Action action) {
    try {
        action();
    } catch (const RepositoryError&) {
        return true;
    }
    return false;
}

bool has(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

bool anyContains(const std::vector<std::string>& messages, const std::string& needle) {
    for (const std::string& m : messages) {
        if (has(m, needle)) return true;
    }
    return false;
}

std::vector<std::string> numbersOf(const std::vector<Course>& courses) {
    std::vector<std::string> numbers;
    for (const Course& c : courses) numbers.push_back(c.getCourseNumber());
    return numbers;
}

const char* kGoodCsv =
    "MATH101,Calculus I\n"
    "MATH201,Discrete Mathematics,MATH101\n"
    "CSCI100,Introduction to Computer Science\n"
    "CSCI101,Programming,CSCI100\n"
    "CSCI200,Data Structures,CSCI101\n"
    "CSCI300,Algorithms,CSCI200,MATH201\n";

}  // namespace

// ---- persistence ----

TEST(sqlite_courses_survive_closing_and_reopening_the_database) {
    TempDatabase file;
    {
        SqliteCourseRepository repo(file.path());
        CHECK(repo.insert(Course("CSCI100", "Intro")));
        CHECK(repo.insert(Course("CSCI200", "Data Structures", {"CSCI100"})));
    }
    SqliteCourseRepository reopened(file.path());
    CHECK_EQ(reopened.size(), std::size_t(2));
    CHECK_EQ(reopened.find("CSCI200")->getCourseName(), std::string("Data Structures"));
    CHECK((reopened.find("CSCI200")->getPrerequisites() == std::vector<std::string>{"CSCI100"}));
    CHECK((reopened.prerequisiteChain("CSCI200") == std::vector<std::string>{"CSCI100"}));
}

TEST(sqlite_memory_databases_are_separate_from_each_other) {
    SqliteCourseRepository first(":memory:");
    SqliteCourseRepository second(":memory:");
    first.insert(Course("CSCI100", "Intro"));
    CHECK_EQ(first.size(), std::size_t(1));
    CHECK_EQ(second.size(), std::size_t(0));
}

TEST(sqlite_a_new_file_gets_the_schema_and_a_version) {
    TempDatabase file;
    { SqliteCourseRepository repo(file.path()); }
    RawConnection raw(file.path());
    CHECK_EQ(raw.first("PRAGMA user_version"), std::string("1"));
    CHECK_EQ(raw.first("SELECT count(*) FROM sqlite_schema WHERE name IN ('courses', 'prerequisites')"), std::string("2"));
    CHECK_EQ(raw.first("SELECT name FROM sqlite_schema WHERE type = 'index' AND name NOT LIKE 'sqlite_%'"),
             std::string("prerequisites_by_prereq"));
}

// ---- files that are not usable ----

TEST(sqlite_refuses_a_file_that_is_not_a_database) {
    TempDatabase file;
    {
        std::ofstream out(file.path(), std::ios::binary);
        out << std::string(4096, 'x');
    }
    CHECK(throwsRepositoryError([&] { SqliteCourseRepository repo(file.path()); }));
}

TEST(sqlite_refuses_a_database_that_belongs_to_something_else) {
    TempDatabase file;
    {
        RawConnection raw(file.path());
        CHECK_EQ(raw.run("CREATE TABLE courses (id INTEGER, title TEXT)"), SQLITE_OK);
    }
    CHECK(throwsRepositoryError([&] { SqliteCourseRepository repo(file.path()); }));
    RawConnection raw(file.path());  // and it was left as it was
    CHECK_EQ(raw.first("SELECT count(*) FROM sqlite_schema"), std::string("1"));
}

TEST(sqlite_refuses_a_database_with_a_newer_schema_version) {
    TempDatabase file;
    { SqliteCourseRepository repo(file.path()); }
    {
        RawConnection raw(file.path());
        raw.run("PRAGMA user_version = 99");
    }
    CHECK(throwsRepositoryError([&] { SqliteCourseRepository repo(file.path()); }));
}

TEST(sqlite_reports_a_path_it_cannot_open_and_names_it) {
    const std::string path = (std::filesystem::temp_directory_path() / "abcu_no_such_folder" / "x.db").string();
    try {
        SqliteCourseRepository repo(path);
        CHECK(false);
    } catch (const RepositoryError& error) {
        CHECK(has(error.what(), "abcu_no_such_folder"));
    }
}

// ---- the database enforces the rules itself ----

// Everything here is written by a second connection, so none of the program's own checks run
TEST(sqlite_constraints_reject_bad_data_written_directly_to_the_file) {
    TempDatabase file;
    SqliteCourseRepository repo(file.path());
    repo.insert(Course("CSCI100", "Intro"));
    repo.insert(Course("CSCI200", "Data Structures", {"CSCI100"}));

    RawConnection raw(file.path());
    CHECK(raw.rejected("INSERT INTO courses VALUES ('csci300', 'lower case number')"));
    CHECK(raw.rejected("INSERT INTO courses VALUES ('CSCI30', 'short number')"));
    CHECK(raw.rejected("INSERT INTO courses VALUES ('CSCI3000', 'long number')"));
    CHECK(raw.rejected("INSERT INTO courses VALUES ('CSCI100', 'duplicate number')"));
    CHECK(raw.rejected("INSERT INTO courses VALUES ('CSCI300', '')"));
    CHECK(raw.rejected("INSERT INTO courses VALUES ('CSCI300', NULL)"));
    CHECK(raw.rejected("INSERT INTO courses VALUES ('CSCI300', X'4142')"));  // binary data in a TEXT column (STRICT)
    CHECK(raw.rejected("INSERT INTO prerequisites VALUES ('CSCI100', 'CSCI100', 0)"));  // its own prerequisite
    CHECK(raw.rejected("INSERT INTO prerequisites VALUES ('CSCI100', 'CSCI999', 0)"));  // not a course
    CHECK(raw.rejected("INSERT INTO prerequisites VALUES ('CSCI999', 'CSCI100', 0)"));  // not a course
    CHECK(raw.rejected("INSERT INTO prerequisites VALUES ('CSCI200', 'CSCI100', 1)"));  // the link already exists
    CHECK(raw.rejected("INSERT INTO prerequisites VALUES ('CSCI100', 'CSCI200', -1)"));
    CHECK_EQ(raw.first("SELECT count(*) FROM courses"), std::string("2"));
    CHECK_EQ(raw.first("SELECT count(*) FROM prerequisites"), std::string("1"));
}

TEST(sqlite_a_course_that_is_a_prerequisite_cannot_be_deleted_but_its_own_links_go_with_it) {
    TempDatabase file;
    SqliteCourseRepository repo(file.path());
    repo.insert(Course("CSCI100", "Intro"));
    repo.insert(Course("CSCI200", "Data Structures", {"CSCI100"}));

    RawConnection raw(file.path());
    CHECK(raw.rejected("DELETE FROM courses WHERE course_number = 'CSCI100'"));  // RESTRICT
    CHECK_EQ(raw.first("SELECT count(*) FROM courses"), std::string("2"));
    CHECK_EQ(raw.run("DELETE FROM courses WHERE course_number = 'CSCI200'"), SQLITE_OK);  // CASCADE
    CHECK_EQ(raw.first("SELECT count(*) FROM prerequisites"), std::string("0"));
}

TEST(sqlite_insert_rejects_a_prerequisite_that_is_not_stored_and_changes_nothing) {
    SqliteCourseRepository repo(":memory:");
    CHECK(!repo.insert(Course("CSCI200", "Data Structures", {"CSCI100"})));
    CHECK_EQ(repo.size(), std::size_t(0));  // the course row was rolled back with the failed link
    CHECK(!repo.insert(Course("CSCI100", "Intro", {"CSCI100"})));  // itself
    CHECK(!repo.insert(Course("CSCI300", "Algorithms", {"CSCI100"})));
    CHECK_EQ(repo.size(), std::size_t(0));
}

TEST(sqlite_remove_refuses_a_course_that_is_a_prerequisite_and_removes_the_links_of_one_that_is_not) {
    SqliteCourseRepository repo(":memory:");
    repo.insert(Course("CSCI100", "Intro"));
    repo.insert(Course("CSCI200", "Data Structures", {"CSCI100"}));
    CHECK(!repo.remove("CSCI100"));
    CHECK(repo.find("CSCI100").has_value());
    CHECK(repo.remove("CSCI200"));
    CHECK(repo.findDependents("CSCI100").empty());
    CHECK(repo.remove("CSCI100"));
    CHECK_EQ(repo.size(), std::size_t(0));
}

TEST(sqlite_update_with_an_unknown_prerequisite_keeps_the_old_course) {
    SqliteCourseRepository repo(":memory:");
    repo.insert(Course("CSCI100", "Intro"));
    repo.insert(Course("CSCI200", "Data Structures", {"CSCI100"}));
    CHECK(!repo.update(Course("CSCI200", "Renamed", {"CSCI999"})));
    CHECK_EQ(repo.find("CSCI200")->getCourseName(), std::string("Data Structures"));
    CHECK((repo.find("CSCI200")->getPrerequisites() == std::vector<std::string>{"CSCI100"}));
}

// ---- prerequisites keep the order they were listed in ----

TEST(sqlite_prerequisites_come_back_in_the_order_they_were_given) {
    SqliteCourseRepository repo(":memory:");
    for (const char* number : {"AAAA100", "MMMM100", "ZZZZ100"}) repo.insert(Course(number, "x"));
    repo.insert(Course("CSCI300", "C", {"ZZZZ100", "AAAA100", "MMMM100"}));  // neither sorted nor reverse sorted
    const std::vector<std::string> expected{"ZZZZ100", "AAAA100", "MMMM100"};
    CHECK(repo.find("CSCI300")->getPrerequisites() == expected);
    const std::vector<Course> all = repo.listAll();  // AAAA100, CSCI300, MMMM100, ZZZZ100
    CHECK_EQ(all[1].getCourseNumber(), std::string("CSCI300"));
    CHECK(all[1].getPrerequisites() == expected);

    CHECK(repo.update(Course("CSCI300", "C", {"MMMM100", "ZZZZ100"})));
    CHECK((repo.find("CSCI300")->getPrerequisites() == std::vector<std::string>{"MMMM100", "ZZZZ100"}));
}

// ---- the batch import ----

TEST(sqlite_replace_all_rolls_back_when_a_prerequisite_in_the_batch_is_missing) {
    SqliteCourseRepository repo(":memory:");
    repo.insert(Course("KEEP100", "Keep me"));
    // the failure comes after the courses were added, while the links are being added
    CHECK(!repo.replaceAll({Course("CSCI100", "A"), Course("CSCI200", "B", {"CSCI999"})}));
    CHECK_EQ(repo.size(), std::size_t(1));
    CHECK(repo.find("KEEP100").has_value());
    CHECK(!repo.find("CSCI100").has_value());
}

TEST(sqlite_replace_all_accepts_a_batch_in_any_order_and_prerequisites_that_come_later) {
    SqliteCourseRepository repo(":memory:");
    CHECK(repo.replaceAll({Course("CSCI300", "C", {"CSCI200", "CSCI100"}), Course("CSCI200", "B", {"CSCI100"}),
                           Course("CSCI100", "A")}));
    CHECK((numbersOf(repo.listAll()) == std::vector<std::string>{"CSCI100", "CSCI200", "CSCI300"}));
    CHECK((repo.find("CSCI300")->getPrerequisites() == std::vector<std::string>{"CSCI200", "CSCI100"}));
}

TEST(sqlite_replace_all_clears_the_old_courses_and_their_links) {
    SqliteCourseRepository repo(":memory:");
    repo.insert(Course("OLDD100", "Old"));
    repo.insert(Course("OLDD200", "Older", {"OLDD100"}));
    CHECK(repo.replaceAll({Course("NEWW100", "New")}));
    CHECK_EQ(repo.size(), std::size_t(1));
    CHECK(repo.findDependents("OLDD100").empty());
    CHECK(repo.replaceAll({}));
    CHECK_EQ(repo.size(), std::size_t(0));
}

TEST(sqlite_replace_all_refuses_a_batch_with_a_bad_course_number_and_keeps_the_stored_courses) {
    SqliteCourseRepository repo(":memory:");
    repo.insert(Course("KEEP100", "Keep me"));
    CHECK(!repo.replaceAll({Course("CSCI100", "fine"), Course("bad", "no partition")}));
    CHECK_EQ(repo.size(), std::size_t(1));
}

TEST(sqlite_replace_all_handles_tens_of_thousands_of_courses_in_one_transaction) {
    std::vector<Course> batch;
    for (int letters = 0; letters < 26 * 26; ++letters) {
        for (int n = 0; n < 40; ++n) {
            batch.push_back(Course(std::string("AA") + static_cast<char>('A' + letters / 26) +
                                       static_cast<char>('A' + letters % 26) + std::to_string(100 + n),
                                   "Course"));
        }
    }
    std::mt19937_64 rng(5);
    std::shuffle(batch.begin(), batch.end(), rng);
    TempDatabase file;
    SqliteCourseRepository repo(file.path());
    CHECK(repo.replaceAll(batch));
    CHECK_EQ(repo.size(), std::size_t(26 * 26 * 40));
    const std::vector<Course> all = repo.listAll();
    CHECK_EQ(all.size(), batch.size());
    CHECK(std::is_sorted(all.begin(), all.end()));
}

// ---- the recursive query ----

TEST(sqlite_chain_through_a_long_prerequisite_path_does_not_overflow_anything) {
    // 5000 courses in a line, each one the prerequisite of the next
    auto numberFor = [](int i) {
        char digits[8];
        std::snprintf(digits, sizeof digits, "%03d", i % 1000);
        return std::string("AAA") + static_cast<char>('A' + i / 1000) + digits;
    };
    std::vector<Course> batch;
    for (int i = 0; i < 5000; ++i) {
        std::vector<std::string> prerequisites;
        if (i > 0) prerequisites.push_back(numberFor(i - 1));
        batch.push_back(Course(numberFor(i), "Link", prerequisites));
    }
    SqliteCourseRepository repo(":memory:");
    CHECK(repo.replaceAll(batch));
    const auto chain = repo.prerequisiteChain(numberFor(4999));
    CHECK(chain.has_value());
    CHECK_EQ(chain->size(), std::size_t(4999));
    CHECK(std::is_sorted(chain->begin(), chain->end()));
    CHECK_EQ(chain->front(), numberFor(0));
}

TEST(sqlite_chain_stops_when_the_data_contains_a_loop) {
    // the program never stores a loop, but the file could be written by anything,
    // and UNION is what makes the query finish when it is
    TempDatabase file;
    SqliteCourseRepository repo(file.path());
    repo.insert(Course("CSCI100", "A"));
    repo.insert(Course("CSCI200", "B"));
    {
        RawConnection raw(file.path());
        CHECK_EQ(raw.run("INSERT INTO prerequisites VALUES ('CSCI100', 'CSCI200', 0)"), SQLITE_OK);
        CHECK_EQ(raw.run("INSERT INTO prerequisites VALUES ('CSCI200', 'CSCI100', 0)"), SQLITE_OK);
    }
    CHECK((repo.prerequisiteChain("CSCI100") == std::vector<std::string>{"CSCI200"}));
    CHECK((repo.prerequisiteChain("CSCI200") == std::vector<std::string>{"CSCI100"}));
}

// ---- SQL injection ----

TEST(sqlite_values_are_data_and_never_part_of_the_sql) {
    TempDatabase file;
    SqliteCourseRepository repo(file.path());
    const std::string hostile = "x'); DROP TABLE courses; --";
    CHECK(repo.insert(Course("CSCI100", hostile)));
    CHECK_EQ(repo.find("CSCI100")->getCourseName(), hostile);
    CHECK(!repo.insert(Course("CSCI200'); DROP TABLE courses; --", "x")));  // not a valid number, so refused
    CHECK(!repo.find("CSCI100' OR '1'='1").has_value());
    CHECK(repo.findDependents("CSCI100' OR '1'='1").empty());
    CHECK(!repo.remove("CSCI100' OR '1'='1"));
    CHECK(!repo.prerequisiteChain("CSCI100' OR '1'='1").has_value());
    RawConnection raw(file.path());
    CHECK_EQ(raw.first("SELECT count(*) FROM courses"), std::string("1"));
}

TEST(sqlite_stores_names_exactly_including_quotes_unicode_and_spaces) {
    SqliteCourseRepository repo(":memory:");
    const std::vector<std::string> names{"It's \"quoted\"", "  padded  ", "caf\xC3\xA9 \xE2\x80\x94 na\xC3\xAFve", "100% _wild_ [chars]"};
    int i = 0;
    for (const std::string& name : names) {
        const std::string number = "CSCI" + std::to_string(100 + i++);
        CHECK(repo.insert(Course(number, name)));
        CHECK_EQ(repo.find(number)->getCourseName(), name);
    }
}

// ---- the plans SQLite chooses ----

TEST(sqlite_queries_use_the_indexes_and_do_not_sort_or_scan_when_they_should_not) {
    TempDatabase file;
    SqliteCourseRepository repo(file.path());
    RawConnection raw(file.path());

    const std::string dependents = raw.plan("SELECT course_number FROM prerequisites WHERE prereq_number = 'CSCI100' ORDER BY course_number");
    CHECK(has(dependents, "prerequisites_by_prereq"));
    CHECK(!has(dependents, "SCAN"));
    CHECK(!has(dependents, "TEMP B-TREE"));

    const std::string find = raw.plan("SELECT course_name FROM courses WHERE course_number = 'CSCI100'");
    CHECK(has(find, "SEARCH courses USING PRIMARY KEY"));

    const std::string all = raw.plan("SELECT course_number, course_name FROM courses ORDER BY course_number");
    CHECK(!has(all, "TEMP B-TREE"));  // the courses are already stored in order

    // the foreign key check behind RESTRICT looks the dependents up in the index instead of scanning the links
    const std::string removal = raw.plan("DELETE FROM courses WHERE course_number = 'CSCI100'");
    CHECK(has(removal, "prerequisites_by_prereq"));

    const std::string links = raw.plan("SELECT prereq_number FROM prerequisites WHERE course_number = 'CSCI100'");
    CHECK(has(links, "SEARCH prerequisites USING PRIMARY KEY"));
}

// ---- storage failures ----

TEST(sqlite_throws_when_another_connection_has_the_file_locked_and_the_service_reports_it) {
    TempDatabase file;
    SqliteCourseRepository repo(file.path(), 0);  // do not wait for the lock
    CatalogService service(repo);
    CHECK(service.addCourse(Course("CSCI100", "Intro")).ok);

    {
        RawConnection other(file.path());
        CHECK_EQ(other.run("BEGIN EXCLUSIVE"), SQLITE_OK);

        CHECK(throwsRepositoryError([&] { repo.insert(Course("CSCI200", "Data Structures")); }));
        CHECK(throwsRepositoryError([&] { repo.replaceAll({Course("CSCI300", "x")}); }));

        // the service turns the failure into a result the menu can print
        const OperationResult added = service.addCourse(Course("CSCI200", "Data Structures"));
        CHECK(!added.ok);
        CHECK(anyContains(added.errors, "could not be stored"));
        testfw::TempFile csv("CSCI100,Intro\n");
        const ImportResult imported = service.importCsv(csv.path());
        CHECK(!imported.ok);
        CHECK(anyContains(imported.errors, "could not be stored"));
        CHECK(!service.removeCourse("CSCI100").ok);

        other.run("ROLLBACK");
    }

    // once the lock is gone everything works and nothing was half-written
    CHECK_EQ(repo.size(), std::size_t(1));
    CHECK(service.addCourse(Course("CSCI200", "Data Structures")).ok);
    CHECK_EQ(repo.size(), std::size_t(2));
}

// ---- the service and the menu on the database ----

TEST(sqlite_service_import_persists_and_a_second_import_does_not_duplicate) {
    TempDatabase file;
    testfw::TempFile csv(kGoodCsv);
    {
        SqliteCourseRepository repo(file.path());
        CatalogService service(repo);
        CHECK(service.importCsv(csv.path()).ok);
        CHECK(service.importCsv(csv.path()).ok);
        CHECK_EQ(service.courseCount(), std::size_t(6));
    }
    SqliteCourseRepository repo(file.path());
    CatalogService service(repo);
    CHECK_EQ(service.listCourses().size(), std::size_t(6));
    CHECK_EQ(service.listCourses().front().getCourseNumber(), std::string("CSCI100"));
    CHECK((*service.prerequisiteChain("CSCI300") ==
           std::vector<std::string>{"CSCI100", "CSCI101", "CSCI200", "MATH101", "MATH201"}));
}

TEST(sqlite_service_import_with_a_bad_row_keeps_the_stored_catalog) {
    TempDatabase file;
    SqliteCourseRepository repo(file.path());
    CatalogService service(repo);
    testfw::TempFile good(kGoodCsv);
    service.importCsv(good.path());
    testfw::TempFile bad("CSCI100,Intro\nCSCI200,,CSCI100\n");
    CHECK(!service.importCsv(bad.path()).ok);
    CHECK_EQ(service.courseCount(), std::size_t(6));
}

TEST(sqlite_service_applies_the_same_rules_as_with_the_in_memory_repository) {
    SqliteCourseRepository repo(":memory:");
    CatalogService service(repo);
    testfw::TempFile good(kGoodCsv);
    service.importCsv(good.path());

    CHECK(anyContains(service.addCourse(Course("CSCI100", "Dup")).errors, "already exists"));
    CHECK(anyContains(service.addCourse(Course("CSCI350", "OS", {"CSCI999"})).errors, "not in the catalog"));
    CHECK(service.addCourse(Course("CSCI350", "Operating Systems", {"CSCI200"})).ok);
    const OperationResult cycle = service.editCourse(Course("CSCI200", "Data Structures", {"CSCI300"}));
    CHECK(!cycle.ok);
    CHECK(anyContains(cycle.errors, "cycle"));
    CHECK(service.editCourse(Course("CSCI300", "Advanced Algorithms", {"CSCI200"})).ok);
    CHECK(anyContains(service.removeCourse("CSCI200").errors, "CSCI300"));
    CHECK(service.removeCourse("CSCI350").ok);
}

// The same random sequence of add, edit, and remove runs on both repositories through the
// service; every answer and the final catalog have to match
TEST(sqlite_and_in_memory_repositories_agree_under_random_operations) {
    const std::vector<std::string> pool = [] {
        std::vector<std::string> numbers;
        for (const char* department : {"AAAA", "AABB", "BBBB"}) {
            for (int n = 100; n < 110; ++n) numbers.push_back(std::string(department) + std::to_string(n));
        }
        return numbers;
    }();
    std::mt19937_64 rng(77);
    InMemoryCourseRepository memoryRepo;
    SqliteCourseRepository sqliteRepo(":memory:");
    CatalogService memory(memoryRepo);
    CatalogService sqlite(sqliteRepo);

    for (int step = 0; step < 3000; ++step) {
        const std::string number = pool[rng() % pool.size()];
        std::vector<std::string> prerequisites;
        const std::size_t wanted = rng() % 4;
        for (std::size_t i = 0; i < wanted; ++i) {
            const std::string pick = pool[rng() % pool.size()];
            if (std::find(prerequisites.begin(), prerequisites.end(), pick) == prerequisites.end()) prerequisites.push_back(pick);
        }
        const Course course(number, "n" + std::to_string(step), prerequisites);
        const unsigned choice = static_cast<unsigned>(rng() % 100);
        if (choice < 45) {
            CHECK_EQ(memory.addCourse(course).ok, sqlite.addCourse(course).ok);
        } else if (choice < 75) {
            CHECK_EQ(memory.editCourse(course).ok, sqlite.editCourse(course).ok);
        } else if (choice < 95) {
            CHECK_EQ(memory.removeCourse(number).ok, sqlite.removeCourse(number).ok);
        } else {
            CHECK(memory.prerequisiteChain(number) == sqlite.prerequisiteChain(number));
        }
    }

    const std::vector<Course> a = memory.listCourses();
    const std::vector<Course> b = sqlite.listCourses();
    CHECK_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i) CHECK_EQ(a[i].toString(), b[i].toString());
    for (const std::string& number : pool) {
        CHECK(memory.prerequisiteChain(number) == sqlite.prerequisiteChain(number));
        CHECK(memoryRepo.findDependents(number) == sqliteRepo.findDependents(number));
    }
}

// A session on a real file, then a second session on the same file
static std::string session(const std::string& dbPath, const std::string& csvPath, const std::string& input) {
    SqliteCourseRepository repo(dbPath);
    CatalogService service(repo);
    std::istringstream in(input);
    std::ostringstream out;
    Menu(service, in, out, csvPath).run();
    return out.str();
}

TEST(sqlite_menu_catalog_is_still_there_in_the_next_session) {
    TempDatabase file;
    testfw::TempFile csv("CSCI100,Introduction to Computer Science\nCSCI200,Data Structures,CSCI100\n");
    const std::string first = session(file.path(), csv.path(), "1\n4\nCSCI300\nAlgorithms\nCSCI200\n9\n");
    CHECK(has(first, "File loaded successfully. 2 courses loaded."));
    CHECK(has(first, "CSCI300 added."));

    const std::string second = session(file.path(), csv.path(), "2\n9\n");  // nothing is loaded in this session
    CHECK(has(second, "CSCI100, Introduction to Computer Science"));
    CHECK(has(second, "CSCI300, Algorithms\nPrerequisites: CSCI200"));
    CHECK(!has(second, "No course data available."));
}

TEST(sqlite_menu_asks_before_a_load_replaces_courses_that_are_already_stored) {
    TempDatabase file;
    testfw::TempFile csv("CSCI100,Introduction to Computer Science\n");
    session(file.path(), csv.path(), "1\n4\nCSCI200\nAdded by hand\n\n9\n");

    const std::string declined = session(file.path(), csv.path(), "1\nn\n2\n9\n");
    CHECK(has(declined, "Loading replaces the 2 courses in the catalog. Continue? (y/n): "));
    CHECK(has(declined, "Cancelled."));
    CHECK(has(declined, "CSCI200, Added by hand"));

    const std::string accepted = session(file.path(), csv.path(), "1\ny\n2\n9\n");
    CHECK(has(accepted, "File loaded successfully. 1 courses loaded."));
    CHECK(!has(accepted, "CSCI200, Added by hand"));
}
