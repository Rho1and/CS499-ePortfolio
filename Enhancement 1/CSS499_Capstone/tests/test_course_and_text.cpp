#include <sstream>

#include "abcu/Course.h"
#include "abcu/Text.h"
#include "test_framework.h"

using namespace abcu;

TEST(course_toString_without_prerequisites) {
    CHECK_EQ(Course("CSCI100", "Intro").toString(), std::string("CSCI100, Intro\n"));
}

TEST(course_toString_with_prerequisites) {
    Course course("CSCI300", "Algorithms", {"CSCI200", "MATH201"});
    CHECK_EQ(course.toString(), std::string("CSCI300, Algorithms\nPrerequisites: CSCI200, MATH201\n"));
}

TEST(course_identity_is_the_course_number) {
    CHECK(Course("CSCI100", "A") == Course("CSCI100", "B"));
    CHECK(Course("CSCI100", "A") < Course("CSCI101", "A"));
    CHECK(!(Course("CSCI101", "A") < Course("CSCI100", "A")));
}

TEST(course_number_format_accepts_four_capitals_and_three_digits) {
    CHECK(isValidCourseNumber("CSCI200"));
    CHECK(isValidCourseNumber("MATH101"));
    CHECK(isValidCourseNumber("ZZZZ999"));
}

TEST(course_number_format_rejects_everything_else) {
    CHECK(!isValidCourseNumber(""));
    CHECK(!isValidCourseNumber("csci200"));    // lower case
    CHECK(!isValidCourseNumber("CSCI 200"));   // space
    CHECK(!isValidCourseNumber("CSC200"));     // three letters
    CHECK(!isValidCourseNumber("CSCI20"));     // two digits
    CHECK(!isValidCourseNumber("CSCI2000"));   // four digits
    CHECK(!isValidCourseNumber("CSCI20A"));    // letter in the digits
    CHECK(!isValidCourseNumber("2SCI200"));    // digit in the letters
    CHECK(!isValidCourseNumber("CSCI200\r"));  // stray carriage return
    CHECK(!isValidCourseNumber(std::string("CSCI200\0", 8)));  // embedded NUL
}

TEST(text_trim_and_upper) {
    CHECK_EQ(text::trim("  a b \t\r\n"), std::string("a b"));
    CHECK_EQ(text::trim("   "), std::string(""));
    CHECK_EQ(text::toUpper("csci200"), std::string("CSCI200"));
}

TEST(text_splitFields_keeps_empty_fields_including_trailing) {
    const auto fields = text::splitFields("a,,b,");
    CHECK_EQ(fields.size(), std::size_t(4));
    CHECK_EQ(fields[1], std::string(""));
    CHECK_EQ(fields[3], std::string(""));
}

TEST(text_sanitize_replaces_control_characters_and_truncates) {
    CHECK_EQ(text::sanitizeForDisplay("a\x1b[31mb"), std::string("a?[31mb"));
    CHECK_EQ(text::sanitizeForDisplay(std::string(100, 'x'), 10), std::string(10, 'x') + "...");
}

TEST(text_readBoundedLine_never_buffers_more_than_the_limit) {
    std::istringstream in(std::string(5000, 'a') + "\nshort\n");
    std::string line;
    CHECK(text::readBoundedLine(in, line, 100) == text::LineStatus::TooLong);
    CHECK_EQ(line.size(), std::size_t(100));
    // The rest of the long line was discarded, so the next read starts on the next line.
    CHECK(text::readBoundedLine(in, line, 100) == text::LineStatus::Ok);
    CHECK_EQ(line, std::string("short"));
    CHECK(text::readBoundedLine(in, line, 100) == text::LineStatus::EndOfInput);
}

TEST(text_readBoundedLine_returns_a_final_line_without_a_newline) {
    std::istringstream in("last");
    std::string line;
    CHECK(text::readBoundedLine(in, line, 100) == text::LineStatus::Ok);
    CHECK_EQ(line, std::string("last"));
}
