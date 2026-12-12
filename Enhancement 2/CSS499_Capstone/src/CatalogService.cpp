#include "abcu/CatalogService.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <unordered_set>

#include "abcu/CsvParser.h"
#include "abcu/Text.h"
#include "abcu/Validator.h"

namespace abcu {

namespace {

// Returns a failed result with one error message
OperationResult fail(std::string message) {
    OperationResult result;
    result.errors.push_back(std::move(message));
    return result;
}

// Returns the line number at the start of a message like "line 12: ...";
// messages without a line number sort after the numbered ones
std::size_t lineOf(const std::string& message) {
    if (message.compare(0, 5, "line ") != 0) return static_cast<std::size_t>(-1);
    return static_cast<std::size_t>(std::strtoull(message.c_str() + 5, nullptr, 10));
}

// Returns a successful result
OperationResult success() {
    OperationResult result;
    result.ok = true;
    return result;
}

}  // namespace

// Adds an error for each valid prerequisite number that is not in the catalog
// (a prerequisite with a bad format is already reported by validateCourseFields)
void CatalogService::addMissingPrerequisiteErrors(const Course& course, std::vector<std::string>& errors) const {
    for (const std::string& prereq : course.getPrerequisites()) {
        if (isValidCourseNumber(prereq) && !repo_.find(prereq)) {
            errors.push_back("prerequisite " + prereq + " is not in the catalog");
        }
    }
}

/*
 * Method: importCsv
 * -----------------
 * Loads courses from a CSV file. The file is parsed and validated first, and the stored
 * courses are only replaced if every line is good. If anything is wrong, nothing changes.
 *
 * Parameters:
 *  - path: the CSV file to load
 *
 * Returns:
 *  - ok and the number of courses loaded, or the errors found in order by line number
 */
ImportResult CatalogService::importCsv(const std::string& path) {
    ImportResult result;

    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        result.errors.push_back("could not open '" + text::sanitizeForDisplay(path) + "'");
        return result;
    }

    ParseResult parsed = CsvParser::parse(file);
    result.errors = std::move(parsed.errors);

    if (parsed.entries.empty() && result.errors.empty()) {
        result.errors.push_back("the file contains no course records");
        return result;
    }

    // missing prerequisites and cycles are only checked when every line parsed,
    // otherwise a bad line would make its course look missing
    const bool parsedCleanly = result.errors.empty();
    for (std::string& message : validateCatalog(parsed.entries, parsedCleanly)) {
        if (result.errors.size() >= kMaxReportedErrors) break;
        result.errors.push_back(std::move(message));
    }

    if (!result.errors.empty()) {
        std::stable_sort(result.errors.begin(), result.errors.end(),
                         [](const std::string& a, const std::string& b) { return lineOf(a) < lineOf(b); });
        if (result.errors.size() >= kMaxReportedErrors) {
            result.errors.push_back("stopped after " + std::to_string(kMaxReportedErrors) +
                                    " errors; fix these and load again to see any others");
        }
        return result;  // nothing was stored
    }

    std::vector<Course> courses;
    courses.reserve(parsed.entries.size());
    for (CatalogEntry& entry : parsed.entries) courses.push_back(std::move(entry.course));

    if (!repo_.replaceAll(courses)) {
        result.errors.push_back("the catalog could not be stored; the previous catalog was kept");
        return result;
    }
    result.ok = true;
    result.imported = courses.size();
    return result;
}

// Adds a course if it is valid, its prerequisites exist, and the number is not already used
OperationResult CatalogService::addCourse(const Course& course) {
    OperationResult result;
    result.errors = validateCourseFields(course);
    addMissingPrerequisiteErrors(course, result.errors);
    if (!result.errors.empty()) return result;

    // a new course has no dependents yet, so it cannot create a cycle
    if (!repo_.insert(course)) {
        return fail("course " + course.getCourseNumber() + " already exists");
    }
    return success();
}

// Replaces the name and prerequisites of an existing course; the new prerequisites may not create a cycle
OperationResult CatalogService::editCourse(const Course& course) {
    OperationResult result;
    result.errors = validateCourseFields(course);
    if (!repo_.find(course.getCourseNumber())) {
        result.errors.push_back("course " + text::sanitizeForDisplay(course.getCourseNumber()) + " is not in the catalog");
    }
    addMissingPrerequisiteErrors(course, result.errors);
    if (!result.errors.empty()) return result;

    if (wouldCreateCycle(repo_, course.getCourseNumber(), course.getPrerequisites())) {
        return fail("those prerequisites would create a cycle through " + course.getCourseNumber());
    }
    if (!repo_.update(course)) {
        return fail("course " + course.getCourseNumber() + " could not be updated");
    }
    return success();
}

// Removes a course unless another course has it as a prerequisite
OperationResult CatalogService::removeCourse(const std::string& courseNumber) {
    if (!repo_.find(courseNumber)) {
        return fail("course " + text::sanitizeForDisplay(courseNumber) + " is not in the catalog");
    }
    const std::vector<std::string> dependents = repo_.findDependents(courseNumber);
    if (!dependents.empty()) {
        std::string message = courseNumber + " cannot be removed because it is a prerequisite of:";
        for (const std::string& dependent : dependents) message += " " + dependent;
        return fail(message);
    }
    if (!repo_.remove(courseNumber)) {
        return fail("course " + courseNumber + " could not be removed");
    }
    return success();
}

// Returns the course matching the given number, or nothing if not found
std::optional<Course> CatalogService::findCourse(const std::string& courseNumber) const {
    return repo_.find(courseNumber);
}

// Returns all courses in course number order
std::vector<Course> CatalogService::listCourses() const {
    return repo_.listAll();
}

/*
 * Method: prerequisiteChain
 * -------------------------
 * Collects every course that must be taken before the given course, including the
 * prerequisites of its prerequisites. A course shared by several paths is listed once.
 * Uses a loop and a visited set instead of recursion, so a long chain cannot overflow
 * the stack and a cycle cannot cause an endless loop.
 *
 * Parameters:
 *  - courseNumber: the course to start from
 *
 * Returns:
 *  - the course numbers in sorted order, or nothing if the course does not exist
 */
std::optional<std::vector<std::string>> CatalogService::prerequisiteChain(const std::string& courseNumber) const {
    const std::optional<Course> root = repo_.find(courseNumber);
    if (!root) return std::nullopt;

    std::unordered_set<std::string> visited;
    std::vector<std::string> pending = root->getPrerequisites();
    while (!pending.empty()) {
        std::string current = std::move(pending.back());
        pending.pop_back();
        if (current == courseNumber || !visited.insert(current).second) continue;
        const std::optional<Course> course = repo_.find(current);
        if (!course) continue;
        for (const std::string& next : course->getPrerequisites()) pending.push_back(next);
    }

    std::vector<std::string> chain(visited.begin(), visited.end());
    std::sort(chain.begin(), chain.end());
    return chain;
}

}  // namespace abcu
