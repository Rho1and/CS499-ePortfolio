#pragma once

#include <cstddef>
#include <istream>
#include <string>
#include <vector>

/*
 * Text helpers shared by the CSV parser and the menu.
 * Both the CSV file and the console are treated as untrusted input, so the bounded
 * line reader and the display sanitizer are used for both.
 */
namespace abcu::text {

// Removes leading and trailing whitespace
inline std::string trim(const std::string& s) {
    const char* ws = " \t\r\n\f\v";
    const std::size_t first = s.find_first_not_of(ws);
    if (first == std::string::npos) return {};
    const std::size_t last = s.find_last_not_of(ws);
    return s.substr(first, last - first + 1);
}

// Converts a-z to A-Z
inline std::string toUpper(std::string s) {
    for (char& c : s) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return s;
}

// Returns true if the string contains a control character
inline bool hasControlChars(const std::string& s) {
    for (unsigned char c : s) {
        if (c < 0x20 || c == 0x7f) return true;
    }
    return false;
}

/*
 * Function: sanitizeForDisplay
 * ----------------------------
 * Makes untrusted text safe to print. Control characters (including terminal escape
 * sequences) are replaced with '?', and long text is cut off with "...".
 *
 * Parameters:
 *  - s: the text to clean
 *  - maxLen: the most characters to keep before cutting the text off
 */
inline std::string sanitizeForDisplay(const std::string& s, std::size_t maxLen = 60) {
    std::string out;
    for (unsigned char c : s) {
        if (out.size() >= maxLen) {
            out += "...";
            break;
        }
        out += (c < 0x20 || c == 0x7f) ? '?' : static_cast<char>(c);
    }
    return out;
}

/*
 * Function: splitFields
 * ---------------------
 * Splits a line on the delimiter and keeps empty fields, so "a,,b" gives a, "", b
 * and "a,b," gives a, b, "". Splitting with getline drops a trailing empty field.
 *
 * Parameters:
 *  - line: the text to split
 *  - delimiter: the character to split on
 */
inline std::vector<std::string> splitFields(const std::string& line, char delimiter = ',') {
    std::vector<std::string> fields;
    std::string current;
    for (char c : line) {
        if (c == delimiter) {
            fields.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    fields.push_back(current);
    return fields;
}

enum class LineStatus { Ok, TooLong, EndOfInput };

/*
 * Function: readBoundedLine
 * -------------------------
 * Reads one line without ever holding more than maxLength characters. getline would
 * keep reading until it found a newline, so input with no newline could use all the
 * memory. If the line is too long, the rest of it is discarded.
 *
 * Parameters:
 *  - in: the stream to read from
 *  - out: receives the line, without the newline
 *  - maxLength: the most characters to keep
 *
 * Returns:
 *  - Ok if a line was read, TooLong if it was cut off, EndOfInput if nothing was left to read
 */
inline LineStatus readBoundedLine(std::istream& in, std::string& out, std::size_t maxLength) {
    out.clear();
    bool readAnything = false;
    bool tooLong = false;
    char c;
    while (in.get(c)) {
        readAnything = true;
        if (c == '\n') break;
        if (out.size() < maxLength) {
            out.push_back(c);
        } else {
            tooLong = true;
        }
    }
    if (!readAnything) return LineStatus::EndOfInput;
    return tooLong ? LineStatus::TooLong : LineStatus::Ok;
}

}  // namespace abcu::text
