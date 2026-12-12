#include <sstream>

#include "abcu/CsvParser.h"
#include "abcu/InMemoryCourseRepository.h"
#include "abcu/Validator.h"
#include "test_framework.h"

using namespace abcu;

static std::vector<CatalogEntry> entriesFrom(const std::string& text) {
    std::istringstream in(text);
    return CsvParser::parse(in).entries;
}

static bool anyContains(const std::vector<std::string>& messages, const std::string& needle) {
    for (const std::string& m : messages) {
        if (m.find(needle) != std::string::npos) return true;
    }
    return false;
}

// ---- single-course rules ----

TEST(fields_accept_a_good_course) {
    CHECK(validateCourseFields(Course("CSCI300", "Algorithms", {"CSCI200", "MATH201"})).empty());
}

TEST(fields_reject_a_bad_number_and_a_blank_number) {
    CHECK(!validateCourseFields(Course("csci300", "Algorithms")).empty());
    CHECK(!validateCourseFields(Course("", "Algorithms")).empty());
}

// A blank name must be rejected, not treated as a prerequisite
TEST(fields_reject_a_blank_name) {
    CHECK(anyContains(validateCourseFields(Course("CSCI200", "", {"CSCI100"})), "no name"));
}

TEST(fields_reject_overlong_names_and_control_characters) {
    CHECK(!validateCourseFields(Course("CSCI200", std::string(kMaxNameLength + 1, 'x'))).empty());
    CHECK(!validateCourseFields(Course("CSCI200", "Data\x1b[2JStructures")).empty());
}

TEST(fields_reject_self_duplicate_malformed_and_too_many_prerequisites) {
    CHECK(anyContains(validateCourseFields(Course("CSCI200", "Data", {"CSCI200"})), "itself"));
    CHECK(anyContains(validateCourseFields(Course("CSCI200", "Data", {"CSCI100", "CSCI100"})), "more than once"));
    CHECK(anyContains(validateCourseFields(Course("CSCI200", "Data", {"cs100"})), "not a valid course number"));
    std::vector<std::string> many;
    for (int i = 0; i < 17; ++i) many.push_back("CSCI" + std::to_string(100 + i));
    CHECK(anyContains(validateCourseFields(Course("CSCI999", "Data", many)), "more than"));
}

// ---- whole-batch rules ----

TEST(catalog_accepts_a_valid_batch_in_any_order) {
    // CSCI200 appears before its prerequisite; order in the file must not matter.
    CHECK(validateCatalog(entriesFrom("CSCI200,Data,CSCI100\nCSCI100,Intro\n")).empty());
}

TEST(catalog_reports_duplicates_with_both_line_numbers) {
    const auto errors = validateCatalog(entriesFrom("CSCI100,Intro\nCSCI101,Next\nCSCI100,Again\n"));
    CHECK_EQ(errors.size(), std::size_t(1));
    CHECK(errors[0].find("line 3") != std::string::npos);
    CHECK(errors[0].find("line 1") != std::string::npos);
}

TEST(catalog_reports_missing_prerequisites_with_the_line) {
    const auto errors = validateCatalog(entriesFrom("CSCI100,Intro\nCSCI200,Data,CSCI150\n"));
    CHECK_EQ(errors.size(), std::size_t(1));
    CHECK(errors[0].find("line 2") != std::string::npos);
    CHECK(errors[0].find("CSCI150") != std::string::npos);
}

TEST(catalog_detects_a_three_course_cycle) {
    const auto errors = validateCatalog(entriesFrom("CSCI100,A,CSCI300\nCSCI200,B,CSCI100\nCSCI300,C,CSCI200\n"));
    CHECK_EQ(errors.size(), std::size_t(1));
    CHECK(errors[0].find("cycle") != std::string::npos);
}

TEST(catalog_detects_a_two_course_cycle) {
    CHECK(anyContains(validateCatalog(entriesFrom("CSCI100,A,CSCI200\nCSCI200,B,CSCI100\n")), "cycle"));
}

TEST(catalog_does_not_call_a_diamond_a_cycle) {
    // D requires B and C, both of which require A.
    CHECK(validateCatalog(entriesFrom("AAAA100,A\nBBBB100,B,AAAA100\nCCCC100,C,AAAA100\nDDDD100,D,BBBB100,CCCC100\n")).empty());
}

TEST(catalog_skips_reference_checks_when_field_errors_exist) {
    // CSCI300 is missing, but the blank name on line 2 is the real problem; no follow-on "missing" noise.
    const auto errors = validateCatalog(entriesFrom("CSCI100,Intro,CSCI300\nCSCI200,\n"));
    CHECK(!anyContains(errors, "not in the file"));
    CHECK(anyContains(errors, "no name"));
}

TEST(catalog_stops_collecting_at_the_error_cap) {
    std::string text;
    for (int i = 0; i < 500; ++i) text += "bad" + std::to_string(i) + ",Name\n";
    CHECK_EQ(validateCatalog(entriesFrom(text)).size(), kMaxReportedErrors);
}

TEST(catalog_handles_a_very_long_prerequisite_chain_without_overflowing_the_stack) {
    // 50,000 courses in one chain would overflow a recursive depth-first search.
    std::string text;
    // Unique, valid numbers: the four letters count upward in base 26, the digits cycle 000-999.
    auto number = [](int i) {
        const int block = i / 1000;
        std::string letters = "AAAA";
        letters[3] = static_cast<char>('A' + block % 26);
        letters[2] = static_cast<char>('A' + (block / 26) % 26);
        std::string digits = std::to_string(1000 + i % 1000).substr(1);
        return letters + digits;
    };
    for (int i = 0; i < 50000; ++i) {
        text += number(i) + ",Course";
        if (i > 0) text += "," + number(i - 1);
        text += "\n";
    }
    CHECK(validateCatalog(entriesFrom(text)).empty());
}

// ---- cycle check against the live repository ----

TEST(wouldCreateCycle_finds_indirect_cycles_in_the_repository) {
    InMemoryCourseRepository repo;
    repo.insert(Course("CSCI100", "A"));
    repo.insert(Course("CSCI200", "B", {"CSCI100"}));
    repo.insert(Course("CSCI300", "C", {"CSCI200"}));
    CHECK(wouldCreateCycle(repo, "CSCI100", {"CSCI300"}));   // 100 -> 300 -> 200 -> 100
    CHECK(wouldCreateCycle(repo, "CSCI100", {"CSCI100"}));   // itself
    CHECK(!wouldCreateCycle(repo, "CSCI300", {"CSCI100"}));  // 300 -> 100 is fine
}
