#pragma once

#include <cstddef>
#include <istream>
#include <string>
#include <vector>

#include "abcu/Course.h"

namespace abcu {

// A course read from the file and the line it came from, used to report errors by line number
struct CatalogEntry {
    Course course;
    std::size_t line = 0;  // 1-based line number; 0 if the course did not come from a file
};

// Longest line the parser accepts; longer lines are reported and skipped
constexpr std::size_t kMaxCsvLineLength = 1024;

// Most errors collected before stopping, so a bad file cannot produce an endless list
constexpr std::size_t kMaxReportedErrors = 25;

// Courses that were read and the errors found, each starting with "line N: "
struct ParseResult {
    std::vector<CatalogEntry> entries;
    std::vector<std::string> errors;
};

/*
 * Class: CsvParser
 * ----------------
 * Reads CSV text into courses. It only splits the text into fields; Validator decides
 * whether a course is valid and nothing here touches storage.
 *
 * Line format: courseNumber,courseName[,prerequisite...]
 *
 * The parser:
 *  - accepts Windows line endings and a UTF-8 byte-order mark at the start of the file
 *  - skips blank lines
 *  - trims each field and drops empty prerequisite fields (from extra commas)
 *  - reports lines that are too long or have fewer than two fields
 *
 * There is no quoting, so a course name cannot contain a comma.
 */
class CsvParser {
public:
    static ParseResult parse(std::istream& input);  // Reads all lines from the stream
};

}  // namespace abcu
