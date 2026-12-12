#include "abcu/Validator.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

#include "abcu/Text.h"

namespace abcu {

namespace {

// Returns the text in quotes and safe to print
std::string shown(const std::string& s) {
    return "'" + text::sanitizeForDisplay(s) + "'";
}

// Adds "line N: " to the message when the line number is known
std::string withLine(const CatalogEntry& entry, const std::string& message) {
    if (entry.line == 0) return message;
    return "line " + std::to_string(entry.line) + ": " + message;
}

// Adds an error unless the limit was already reached; returns false once the limit is reached
bool addError(std::vector<std::string>& errors, std::string message) {
    if (errors.size() >= kMaxReportedErrors) return false;
    errors.push_back(std::move(message));
    return errors.size() < kMaxReportedErrors;
}

/*
 * Function: findCycles
 * --------------------
 * Adds one error for each prerequisite cycle found. Uses a depth-first search with a
 * loop instead of recursion, so a long chain of prerequisites cannot overflow the stack.
 * Each course is marked white (not visited), grey (on the current path), or black (done);
 * reaching a grey course again means the path has looped back on itself.
 *
 * Parameters:
 *  - entries: the courses to check
 *  - errors: receives an error for each cycle
 */
void findCycles(const std::vector<CatalogEntry>& entries, std::vector<std::string>& errors) {
    // give each course number an index, then build the list of prerequisites for each course
    std::unordered_map<std::string, std::size_t> indexOf;
    indexOf.reserve(entries.size());
    for (std::size_t i = 0; i < entries.size(); ++i) {
        indexOf.emplace(entries[i].course.getCourseNumber(), i);
    }

    std::vector<std::vector<std::size_t>> edges(entries.size());
    for (std::size_t i = 0; i < entries.size(); ++i) {
        for (const std::string& prereq : entries[i].course.getPrerequisites()) {
            auto it = indexOf.find(prereq);
            if (it != indexOf.end()) edges[i].push_back(it->second);
        }
    }

    enum Colour : unsigned char { White, Grey, Black };
    std::vector<Colour> colour(entries.size(), White);

    // one entry per course on the current path: the course and the next prerequisite to look at
    struct Frame {
        std::size_t node;
        std::size_t nextEdge;
    };
    std::vector<Frame> stack;

    for (std::size_t start = 0; start < entries.size(); ++start) {
        if (colour[start] != White) continue;
        colour[start] = Grey;
        stack.push_back({start, 0});

        while (!stack.empty()) {
            const std::size_t node = stack.back().node;
            if (stack.back().nextEdge < edges[node].size()) {
                const std::size_t next = edges[node][stack.back().nextEdge++];
                if (colour[next] == White) {
                    colour[next] = Grey;
                    stack.push_back({next, 0});
                } else if (colour[next] == Grey) {
                    // next is already on the path, so the path from next to here is a cycle
                    std::string path;
                    bool inCycle = false;
                    for (const Frame& frame : stack) {
                        if (frame.node == next) inCycle = true;
                        if (inCycle) path += entries[frame.node].course.getCourseNumber() + " -> ";
                    }
                    path += entries[next].course.getCourseNumber();
                    if (!addError(errors, "prerequisite cycle: " + path)) return;
                }
            } else {
                // every prerequisite of this course has been checked
                colour[node] = Black;
                stack.pop_back();
            }
        }
    }
}

}  // namespace

// Checks one course by itself; see Validator.h
std::vector<std::string> validateCourseFields(const Course& course) {
    std::vector<std::string> errors;
    const std::string& number = course.getCourseNumber();
    const std::string& name = course.getCourseName();
    const auto& prereqs = course.getPrerequisites();

    if (!isValidCourseNumber(number)) {
        errors.push_back("course number " + shown(number) +
                         " is not valid (expected four capital letters then three digits, such as CSCI200)");
    }

    if (name.empty()) {
        errors.push_back("course " + shown(number) + " has no name");
    } else if (name.size() > kMaxNameLength) {
        errors.push_back("course " + shown(number) + " has a name longer than " +
                         std::to_string(kMaxNameLength) + " characters");
    } else if (text::hasControlChars(name)) {
        errors.push_back("course " + shown(number) + " has a name containing control characters");
    }

    if (prereqs.size() > kMaxPrerequisites) {
        errors.push_back("course " + shown(number) + " lists more than " +
                         std::to_string(kMaxPrerequisites) + " prerequisites");
    }

    // only check up to the limit so a huge list is not processed
    std::unordered_set<std::string> seen;
    const std::size_t toCheck = std::min(prereqs.size(), kMaxPrerequisites);
    for (std::size_t i = 0; i < toCheck; ++i) {
        const std::string& prereq = prereqs[i];
        if (!isValidCourseNumber(prereq)) {
            errors.push_back("prerequisite " + shown(prereq) + " of " + shown(number) + " is not a valid course number");
        } else if (prereq == number) {
            errors.push_back("course " + shown(number) + " lists itself as a prerequisite");
        } else if (!seen.insert(prereq).second) {
            errors.push_back("course " + shown(number) + " lists prerequisite " + prereq + " more than once");
        }
    }
    return errors;
}

// Checks a group of courses that are about to be loaded together; see Validator.h
std::vector<std::string> validateCatalog(const std::vector<CatalogEntry>& entries, bool checkReferences) {
    std::vector<std::string> errors;

    // check each course and look for repeated course numbers
    std::unordered_map<std::string, std::size_t> firstLine;
    firstLine.reserve(entries.size());
    for (const CatalogEntry& entry : entries) {
        for (const std::string& message : validateCourseFields(entry.course)) {
            if (!addError(errors, withLine(entry, message))) return errors;
        }
        const std::string& number = entry.course.getCourseNumber();
        auto inserted = firstLine.emplace(number, entry.line);
        if (!inserted.second) {
            std::string message = "duplicate course number " + shown(number);
            if (inserted.first->second != 0) message += " (first defined on line " + std::to_string(inserted.first->second) + ")";
            if (!addError(errors, withLine(entry, message))) return errors;
        }
    }
    if (!errors.empty() || !checkReferences) return errors;

    // every prerequisite must be in the group; the order in the file does not matter
    for (const CatalogEntry& entry : entries) {
        for (const std::string& prereq : entry.course.getPrerequisites()) {
            if (firstLine.find(prereq) == firstLine.end()) {
                const std::string message = entry.course.getCourseNumber() + " requires " + prereq +
                                            ", which is not in the file";
                if (!addError(errors, withLine(entry, message))) return errors;
            }
        }
    }
    if (!errors.empty()) return errors;

    // the prerequisites must not form a cycle
    findCycles(entries, errors);
    return errors;
}

// Checks whether new prerequisites would create a cycle; see Validator.h
bool wouldCreateCycle(const CourseRepository& repo, const std::string& number,
                      const std::vector<std::string>& prereqs) {
    std::vector<std::string> pending(prereqs.begin(), prereqs.end());
    std::unordered_set<std::string> visited;

    // follow the prerequisites down from each new one; reaching the course itself is a cycle
    while (!pending.empty()) {
        const std::string current = std::move(pending.back());
        pending.pop_back();
        if (current == number) return true;
        if (!visited.insert(current).second) continue;
        const std::optional<Course> course = repo.find(current);
        if (!course) continue;
        for (const std::string& next : course->getPrerequisites()) pending.push_back(next);
    }
    return false;
}

}  // namespace abcu
