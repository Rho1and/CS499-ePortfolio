#include "abcu/CsvParser.h"

#include "abcu/Text.h"

namespace abcu {

/*
 * Method: parse
 * -------------
 * Reads the stream one line at a time and turns each line into a course. Lines with
 * problems are reported and skipped, and reading stops once the error limit is reached.
 *
 * Parameters:
 *  - input: the stream to read, such as an open CSV file
 *
 * Returns:
 *  - the courses that were read with their line numbers, and the errors that were found
 */
ParseResult CsvParser::parse(std::istream& input) {
    ParseResult result;
    std::string line;
    std::size_t lineNumber = 0;

    while (true) {
        const text::LineStatus status = text::readBoundedLine(input, line, kMaxCsvLineLength);
        if (status == text::LineStatus::EndOfInput) break;
        ++lineNumber;

        // enough errors have been found, stop reading
        if (result.errors.size() >= kMaxReportedErrors) break;

        if (status == text::LineStatus::TooLong) {
            result.errors.push_back("line " + std::to_string(lineNumber) + ": line is longer than " +
                                    std::to_string(kMaxCsvLineLength) + " characters");
            continue;
        }

        // a byte-order mark can only appear at the start of the file
        if (lineNumber == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);

        // skip blank lines, including a line with only a carriage return
        if (text::trim(line).empty()) continue;

        // trimming also removes the carriage return from Windows line endings
        std::vector<std::string> fields = text::splitFields(line);
        for (std::string& field : fields) field = text::trim(field);

        if (fields.size() < 2) {
            result.errors.push_back("line " + std::to_string(lineNumber) +
                                    ": expected a course number and a course name separated by a comma");
            continue;
        }

        // do not keep empty prerequisite fields
        std::vector<std::string> prerequisites;
        for (std::size_t i = 2; i < fields.size(); ++i) {
            if (!fields[i].empty()) prerequisites.push_back(fields[i]);
        }

        result.entries.push_back({Course(fields[0], fields[1], std::move(prerequisites)), lineNumber});
    }
    return result;
}

}  // namespace abcu
