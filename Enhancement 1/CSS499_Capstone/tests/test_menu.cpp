#include <sstream>

#include "abcu/CatalogService.h"
#include "abcu/InMemoryCourseRepository.h"
#include "abcu/Menu.h"
#include "test_framework.h"

using namespace abcu;

static const char* kCsv =
    "CSCI100,Introduction to Computer Science\n"
    "CSCI200,Data Structures,CSCI100\n"
    "CSCI300,Algorithms,CSCI200\n";

// Runs a scripted console session and returns everything the menu printed.
static std::string session(const std::string& csvPath, const std::string& input) {
    InMemoryCourseRepository repo;
    CatalogService service(repo);
    std::istringstream in(input);
    std::ostringstream out;
    Menu(service, in, out, csvPath).run();
    return out.str();
}

static bool has(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

TEST(menu_load_then_print_list_shows_courses_in_order) {
    testfw::TempFile file(kCsv);
    const std::string out = session(file.path(), "1\n2\n9\n");
    CHECK(has(out, "File loaded successfully. 3 courses loaded."));
    CHECK(out.find("CSCI100, Introduction") < out.find("CSCI200, Data"));
    CHECK(has(out, "Good bye"));
}

TEST(menu_course_info_accepts_lower_case_and_reports_unknown) {
    testfw::TempFile file(kCsv);
    const std::string out = session(file.path(), "1\n3\ncsci200\n3\nCSCI999\n3\nnot a number\n9\n");
    CHECK(has(out, "CSCI200, Data Structures\nPrerequisites: CSCI100"));
    CHECK(has(out, "CSCI999 not found."));
    CHECK(has(out, "is not a valid course number"));
}

// The menu must stop when input is closed instead of repeating forever
TEST(menu_ends_when_input_is_closed) {
    const std::string out = session("unused.csv", "");
    CHECK(has(out, "Input closed. Good bye"));
}

TEST(menu_ends_when_input_closes_in_the_middle_of_a_prompt) {
    testfw::TempFile file(kCsv);
    const std::string out = session(file.path(), "1\n4\nCSCI400\n");
    CHECK(has(out, "Input closed. Good bye"));
}

TEST(menu_rejects_anything_that_is_not_exactly_one_menu_character) {
    const std::string out = session("unused.csv", "1abc\n\n   \n12\nx\n8\n9\n");
    // six invalid entries, then a clean exit
    std::size_t count = 0;
    for (std::size_t pos = out.find("Invalid Selection"); pos != std::string::npos; pos = out.find("Invalid Selection", pos + 1)) ++count;
    CHECK_EQ(count, std::size_t(6));
    CHECK(has(out, "Good bye"));
}

TEST(menu_rejects_an_overlong_line_without_crashing) {
    const std::string out = session("unused.csv", std::string(5000, 'x') + "\n9\n");
    CHECK(has(out, "too long"));
    CHECK(has(out, "Good bye"));
}

TEST(menu_does_not_echo_control_characters_from_the_console) {
    testfw::TempFile file(kCsv);
    const std::string out = session(file.path(), "1\n3\nCS\x1b[2J\n9\n");
    CHECK(out.find('\x1b') == std::string::npos);
}

TEST(menu_add_edit_remove_round_trip) {
    testfw::TempFile file(kCsv);
    const std::string out = session(file.path(),
        "1\n"
        "4\ncsci350\nOperating Systems\ncsci200, CSCI100\n"   // add, with lower case and spaces
        "3\nCSCI350\n"
        "5\nCSCI350\nSystems Programming\n-\n"               // edit: new name, clear prerequisites
        "3\nCSCI350\n"
        "6\nCSCI350\ny\n"                                    // remove
        "3\nCSCI350\n9\n");
    CHECK(has(out, "CSCI350 added."));
    CHECK(has(out, "CSCI350, Operating Systems\nPrerequisites: CSCI200, CSCI100"));
    CHECK(has(out, "CSCI350 updated."));
    CHECK(has(out, "CSCI350, Systems Programming\n\n"));
    CHECK(has(out, "CSCI350 removed."));
    CHECK(has(out, "CSCI350 not found."));
}

TEST(menu_shows_why_an_invalid_add_or_remove_was_refused) {
    testfw::TempFile file(kCsv);
    const std::string out = session(file.path(),
        "1\n"
        "4\nCSCI400\n\nCSCI999\n"        // blank name and unknown prerequisite
        "6\nCSCI200\ny\n"                // CSCI300 depends on it
        "9\n");
    CHECK(has(out, "The course was not added"));
    CHECK(has(out, "has no name"));
    CHECK(has(out, "CSCI999 is not in the catalog"));
    CHECK(has(out, "cannot be removed because it is a prerequisite of: CSCI300"));
}

TEST(menu_remove_can_be_cancelled) {
    testfw::TempFile file(kCsv);
    const std::string out = session(file.path(), "1\n6\nCSCI300\nn\n3\nCSCI300\n9\n");
    CHECK(has(out, "Cancelled."));
    CHECK(has(out, "CSCI300, Algorithms"));
}

TEST(menu_prerequisite_chain_lists_names) {
    testfw::TempFile file(kCsv);
    const std::string out = session(file.path(), "1\n7\nCSCI300\n7\nCSCI100\n9\n");
    CHECK(has(out, "Everything required before CSCI300:"));
    CHECK(has(out, "  CSCI100, Introduction to Computer Science"));
    CHECK(has(out, "  CSCI200, Data Structures"));
    CHECK(has(out, "CSCI100 has no prerequisites."));
}

TEST(menu_failed_load_reports_line_numbers_and_leaves_the_catalog_alone) {
    testfw::TempFile file("CSCI100,Intro\nCSCI200,\n");
    const std::string out = session(file.path(), "1\n2\n9\n");
    CHECK(has(out, "The file was not loaded"));
    CHECK(has(out, "line 2"));
    CHECK(has(out, "No course data available."));
}
