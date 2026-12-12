#include "abcu/CatalogService.h"
#include "abcu/InMemoryCourseRepository.h"
#include "test_framework.h"

using namespace abcu;

static const char* kGoodCsv =
    "MATH101,Calculus I\n"
    "MATH201,Discrete Mathematics,MATH101\n"
    "CSCI100,Introduction to Computer Science\n"
    "CSCI101,Programming,CSCI100\n"
    "CSCI200,Data Structures,CSCI101\n"
    "CSCI300,Algorithms,CSCI200,MATH201\n";

static bool anyContains(const std::vector<std::string>& messages, const std::string& needle) {
    for (const std::string& m : messages) {
        if (m.find(needle) != std::string::npos) return true;
    }
    return false;
}

// ---- import ----

TEST(import_loads_a_valid_file_in_course_number_order) {
    InMemoryCourseRepository repo;
    CatalogService service(repo);
    testfw::TempFile file(kGoodCsv);
    const ImportResult r = service.importCsv(file.path());
    CHECK(r.ok);
    CHECK_EQ(r.imported, std::size_t(6));
    const auto courses = service.listCourses();
    CHECK_EQ(courses.front().getCourseNumber(), std::string("CSCI100"));
    CHECK_EQ(courses.back().getCourseNumber(), std::string("MATH201"));
}

// Loading the same file twice must not duplicate courses
TEST(import_twice_does_not_duplicate_courses) {
    InMemoryCourseRepository repo;
    CatalogService service(repo);
    testfw::TempFile file(kGoodCsv);
    service.importCsv(file.path());
    service.importCsv(file.path());
    CHECK_EQ(service.listCourses().size(), std::size_t(6));
}

TEST(import_handles_crlf_and_a_byte_order_mark) {
    InMemoryCourseRepository repo;
    CatalogService service(repo);
    testfw::TempFile file(std::string("\xEF\xBB\xBF") + "CSCI100,Intro\r\nCSCI200,Data,CSCI100\r\n");
    CHECK(service.importCsv(file.path()).ok);
    CHECK_EQ(service.findCourse("CSCI200")->getPrerequisites()[0], std::string("CSCI100"));
}

TEST(import_with_any_bad_row_stores_nothing_and_keeps_the_old_catalog) {
    InMemoryCourseRepository repo;
    CatalogService service(repo);
    testfw::TempFile good(kGoodCsv);
    service.importCsv(good.path());

    testfw::TempFile bad("CSCI100,Intro\nCSCI200,,CSCI100\n");  // blank name on line 2
    const ImportResult r = service.importCsv(bad.path());
    CHECK(!r.ok);
    CHECK(anyContains(r.errors, "line 2"));
    CHECK_EQ(service.listCourses().size(), std::size_t(6));  // previous catalog intact
}

TEST(import_reports_every_problem_in_the_invalid_sample_with_line_numbers) {
    InMemoryCourseRepository repo;
    CatalogService service(repo);
    testfw::TempFile file(
        "CSCI100,Intro\n"
        "csci300,Algorithms,CSCI100\n"   // line 2: bad number
        "CSCI200,,CSCI100\n"             // line 3: blank name
        "CSCI100,Again\n"                // line 4: duplicate of line 1
        "JUSTONE\n");                    // line 5: one field
    const ImportResult r = service.importCsv(file.path());
    CHECK(!r.ok);
    CHECK(anyContains(r.errors, "line 2"));
    CHECK(anyContains(r.errors, "line 3"));
    CHECK(anyContains(r.errors, "line 4"));
    CHECK(anyContains(r.errors, "line 5"));
    CHECK_EQ(service.listCourses().size(), std::size_t(0));
}

TEST(import_rejects_cycles_and_missing_prerequisites) {
    InMemoryCourseRepository repo;
    CatalogService service(repo);
    testfw::TempFile cyc("CSCI100,A,CSCI200\nCSCI200,B,CSCI100\n");
    CHECK(anyContains(service.importCsv(cyc.path()).errors, "cycle"));
    testfw::TempFile missing("CSCI100,A,CSCI999\n");
    CHECK(anyContains(service.importCsv(missing.path()).errors, "CSCI999"));
}

TEST(import_of_a_missing_or_empty_file_fails_cleanly) {
    InMemoryCourseRepository repo;
    CatalogService service(repo);
    CHECK(anyContains(service.importCsv("/definitely/not/here.csv").errors, "could not open"));
    testfw::TempFile empty("");
    CHECK(anyContains(service.importCsv(empty.path()).errors, "no course records"));
}

TEST(import_scales_to_tens_of_thousands_of_courses) {
    // loading a large file must stay fast
    std::string text;
    for (int letters = 0; letters < 26 * 26; ++letters) {
        for (int n = 0; n < 40; ++n) {
            text += std::string("AA") + static_cast<char>('A' + letters / 26) + static_cast<char>('A' + letters % 26) +
                    std::to_string(100 + n) + ",Course\n";
        }
    }
    InMemoryCourseRepository repo;
    CatalogService service(repo);
    testfw::TempFile file(text);
    const ImportResult r = service.importCsv(file.path());
    CHECK(r.ok);
    CHECK_EQ(r.imported, std::size_t(26 * 26 * 40));
}

// ---- add / edit / remove ----

static InMemoryCourseRepository loadedRepo() {
    InMemoryCourseRepository repo;
    CatalogService service(repo);
    testfw::TempFile file(kGoodCsv);
    service.importCsv(file.path());
    return repo;
}

TEST(add_stores_a_valid_course) {
    InMemoryCourseRepository repo = loadedRepo();
    CatalogService service(repo);
    CHECK(service.addCourse(Course("CSCI350", "Operating Systems", {"CSCI200"})).ok);
    CHECK(service.findCourse("CSCI350").has_value());
}

TEST(add_rejects_duplicates_unknown_prerequisites_and_bad_fields) {
    InMemoryCourseRepository repo = loadedRepo();
    CatalogService service(repo);
    CHECK(anyContains(service.addCourse(Course("CSCI100", "Dup")).errors, "already exists"));
    CHECK(anyContains(service.addCourse(Course("CSCI350", "OS", {"CSCI999"})).errors, "not in the catalog"));
    CHECK(!service.addCourse(Course("bad", "OS")).ok);
    CHECK(!service.addCourse(Course("CSCI350", "")).ok);
    CHECK_EQ(service.listCourses().size(), std::size_t(6));
}

TEST(edit_changes_name_and_prerequisites) {
    InMemoryCourseRepository repo = loadedRepo();
    CatalogService service(repo);
    CHECK(service.editCourse(Course("CSCI300", "Advanced Algorithms", {"CSCI200"})).ok);
    CHECK_EQ(service.findCourse("CSCI300")->getCourseName(), std::string("Advanced Algorithms"));
    CHECK_EQ(service.findCourse("CSCI300")->getPrerequisites().size(), std::size_t(1));
}

TEST(edit_rejects_a_change_that_would_create_a_cycle) {
    InMemoryCourseRepository repo = loadedRepo();
    CatalogService service(repo);
    // CSCI300 already depends on CSCI200; making CSCI200 depend on CSCI300 closes a loop.
    const OperationResult r = service.editCourse(Course("CSCI200", "Data Structures", {"CSCI300"}));
    CHECK(!r.ok);
    CHECK(anyContains(r.errors, "cycle"));
    CHECK_EQ(service.findCourse("CSCI200")->getPrerequisites()[0], std::string("CSCI101"));  // unchanged
}

TEST(edit_rejects_unknown_course_and_unknown_prerequisite) {
    InMemoryCourseRepository repo = loadedRepo();
    CatalogService service(repo);
    CHECK(!service.editCourse(Course("CSCI999", "Nope")).ok);
    CHECK(!service.editCourse(Course("CSCI300", "Algorithms", {"CSCI999"})).ok);
}

TEST(remove_deletes_a_course_nothing_depends_on) {
    InMemoryCourseRepository repo = loadedRepo();
    CatalogService service(repo);
    CHECK(service.removeCourse("CSCI300").ok);
    CHECK(!service.findCourse("CSCI300").has_value());
}

TEST(remove_refuses_a_course_that_is_someones_prerequisite) {
    InMemoryCourseRepository repo = loadedRepo();
    CatalogService service(repo);
    const OperationResult r = service.removeCourse("CSCI200");
    CHECK(!r.ok);
    CHECK(anyContains(r.errors, "CSCI300"));  // names the dependent
    CHECK(service.findCourse("CSCI200").has_value());
    CHECK(!service.removeCourse("CSCI999").ok);
}

// ---- prerequisite chain ----

TEST(chain_lists_every_direct_and_indirect_prerequisite_once) {
    InMemoryCourseRepository repo = loadedRepo();
    CatalogService service(repo);
    const auto chain = service.prerequisiteChain("CSCI300");
    CHECK(chain.has_value());
    CHECK((*chain == std::vector<std::string>{"CSCI100", "CSCI101", "CSCI200", "MATH101", "MATH201"}));
}

TEST(chain_is_empty_for_a_course_with_no_prerequisites_and_nullopt_for_unknown) {
    InMemoryCourseRepository repo = loadedRepo();
    CatalogService service(repo);
    CHECK(service.prerequisiteChain("CSCI100")->empty());
    CHECK(!service.prerequisiteChain("CSCI999").has_value());
}

TEST(chain_lists_a_shared_prerequisite_only_once_in_a_diamond) {
    InMemoryCourseRepository repo;
    CatalogService service(repo);
    service.addCourse(Course("AAAA100", "A"));
    service.addCourse(Course("BBBB100", "B", {"AAAA100"}));
    service.addCourse(Course("CCCC100", "C", {"AAAA100"}));
    service.addCourse(Course("DDDD100", "D", {"BBBB100", "CCCC100"}));
    CHECK_EQ(service.prerequisiteChain("DDDD100")->size(), std::size_t(3));
}

// The repository is injected, so the service works with any implementation and
// a hand-built catalog can be used without touching the file system.
TEST(service_works_on_a_repository_it_did_not_create) {
    InMemoryCourseRepository repo;
    repo.insert(Course("CSCI100", "Intro"));
    CatalogService service(repo);
    CHECK(service.findCourse("CSCI100").has_value());
}

TEST(import_lists_errors_in_line_order_even_when_found_by_different_stages) {
    InMemoryCourseRepository repo;
    CatalogService service(repo);
    testfw::TempFile file("CSCI100,Intro\nCSCI200,\nCSCI300,Algorithms\nONLYONE\n");  // blank name on 2, one field on 4
    const ImportResult r = service.importCsv(file.path());
    CHECK_EQ(r.errors.size(), std::size_t(2));
    CHECK(r.errors[0].find("line 2") != std::string::npos);
    CHECK(r.errors[1].find("line 4") != std::string::npos);
}
