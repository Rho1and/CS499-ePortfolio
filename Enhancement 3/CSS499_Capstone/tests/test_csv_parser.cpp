#include <sstream>

#include "abcu/CsvParser.h"
#include "test_framework.h"

using namespace abcu;

static ParseResult parseText(const std::string& text) {
    std::istringstream in(text);
    return CsvParser::parse(in);
}

TEST(parser_reads_number_name_and_prerequisites) {
    const ParseResult r = parseText("CSCI300,Algorithms,CSCI200,MATH201\n");
    CHECK(r.errors.empty());
    CHECK_EQ(r.entries.size(), std::size_t(1));
    CHECK_EQ(r.entries[0].course.getCourseNumber(), std::string("CSCI300"));
    CHECK_EQ(r.entries[0].course.getCourseName(), std::string("Algorithms"));
    CHECK_EQ(r.entries[0].course.getPrerequisites().size(), std::size_t(2));
    CHECK_EQ(r.entries[0].line, std::size_t(1));
}

// Windows line endings must not leave a carriage return on the last field
TEST(parser_handles_windows_line_endings) {
    const ParseResult r = parseText("CSCI100,Intro\r\nCSCI200,Data,CSCI100\r\n");
    CHECK(r.errors.empty());
    CHECK_EQ(r.entries.size(), std::size_t(2));
    CHECK_EQ(r.entries[0].course.getCourseName(), std::string("Intro"));
    CHECK_EQ(r.entries[1].course.getPrerequisites()[0], std::string("CSCI100"));
}

TEST(parser_strips_a_byte_order_mark_on_the_first_line_only) {
    const ParseResult r = parseText("\xEF\xBB\xBF" "CSCI100,Intro\nCSCI101,Next\n");
    CHECK(r.errors.empty());
    CHECK_EQ(r.entries[0].course.getCourseNumber(), std::string("CSCI100"));
}

TEST(parser_skips_blank_lines_but_keeps_true_line_numbers) {
    const ParseResult r = parseText("CSCI100,Intro\n\n   \nCSCI101,Next\n");
    CHECK_EQ(r.entries.size(), std::size_t(2));
    CHECK_EQ(r.entries[1].line, std::size_t(4));
}

TEST(parser_drops_empty_prerequisite_fields) {
    const ParseResult r = parseText("CSCI100,Intro,,\nCSCI200,Data,,CSCI100\n");
    CHECK(r.errors.empty());
    CHECK(r.entries[0].course.getPrerequisites().empty());
    CHECK_EQ(r.entries[1].course.getPrerequisites().size(), std::size_t(1));
}

TEST(parser_trims_fields) {
    const ParseResult r = parseText("  CSCI100 ,  Intro to CS  , CSCI050 \n");
    CHECK_EQ(r.entries[0].course.getCourseNumber(), std::string("CSCI100"));
    CHECK_EQ(r.entries[0].course.getCourseName(), std::string("Intro to CS"));
    CHECK_EQ(r.entries[0].course.getPrerequisites()[0], std::string("CSCI050"));
}

TEST(parser_reports_a_line_with_one_field_and_keeps_going) {
    const ParseResult r = parseText("CSCI100,Intro\nJUSTONE\nCSCI101,Next\n");
    CHECK_EQ(r.errors.size(), std::size_t(1));
    CHECK(r.errors[0].find("line 2") != std::string::npos);
    CHECK_EQ(r.entries.size(), std::size_t(2));
}

TEST(parser_reports_overlong_lines_without_storing_them) {
    const ParseResult r = parseText("CSCI100,Intro\n" + std::string(kMaxCsvLineLength + 500, 'x') + "\nCSCI101,Next\n");
    CHECK_EQ(r.errors.size(), std::size_t(1));
    CHECK(r.errors[0].find("line 2") != std::string::npos);
    CHECK_EQ(r.entries.size(), std::size_t(2));
}

TEST(parser_reads_a_final_line_with_no_newline) {
    const ParseResult r = parseText("CSCI100,Intro\nCSCI101,Next");
    CHECK_EQ(r.entries.size(), std::size_t(2));
}

TEST(parser_empty_input_gives_no_entries_and_no_errors) {
    const ParseResult r = parseText("");
    CHECK(r.entries.empty());
    CHECK(r.errors.empty());
}

TEST(parser_stops_collecting_errors_at_the_cap) {
    std::string text;
    for (int i = 0; i < 1000; ++i) text += "BAD\n";
    const ParseResult r = parseText(text);
    CHECK_EQ(r.errors.size(), kMaxReportedErrors);
}
