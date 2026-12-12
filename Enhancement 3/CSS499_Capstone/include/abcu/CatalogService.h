#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "abcu/CourseRepository.h"

namespace abcu {

// Result of add, edit, and remove
struct OperationResult {
    bool ok = false;
    std::vector<std::string> errors;  // empty when ok
};

// Result of loading a CSV file
struct ImportResult {
    bool ok = false;
    std::size_t imported = 0;         // number of courses loaded
    std::vector<std::string> errors;  // empty when ok
};

/*
 * Class: CatalogService
 * ---------------------
 * Applies the program's rules to the course catalog. It does no console input or output
 * and does not know how courses are stored; it uses a CourseRepository for that.
 * Nothing is stored until it has been validated.
 *
 * Rules:
 *  - loading a file is all-or-nothing: if any line is bad, the current courses are kept
 *  - loading a file replaces the current courses, so loading twice does not duplicate them
 *  - a prerequisite must be an existing course and may not create a cycle
 *  - a course that is another course's prerequisite cannot be removed
 *
 * If the storage itself fails (see RepositoryError), loading, adding, editing, and removing
 * report it as an error in their result and change nothing. Reading functions let the
 * RepositoryError through, since there is no result to carry it.
 */
class CatalogService {
public:
    explicit CatalogService(CourseRepository& repo) : repo_(repo) {}

    ImportResult importCsv(const std::string& path);                // Loads courses from a CSV file
    OperationResult addCourse(const Course& course);                // Adds a new course
    OperationResult editCourse(const Course& course);               // Replaces the name and prerequisites of a course
    OperationResult removeCourse(const std::string& courseNumber);  // Removes a course

    std::optional<Course> findCourse(const std::string& courseNumber) const;  // Finds a course by number
    std::vector<Course> listCourses() const;                                  // Returns all courses in order
    std::size_t courseCount() const;                                          // Returns the number of courses

    // Returns every course that must be taken before this one, directly or indirectly,
    // sorted by course number. Returns nothing if the course does not exist.
    std::optional<std::vector<std::string>> prerequisiteChain(const std::string& courseNumber) const;

private:
    // Adds an error for each valid prerequisite number that is not in the catalog
    void addMissingPrerequisiteErrors(const Course& course, std::vector<std::string>& errors) const;

    CourseRepository& repo_;
};

}  // namespace abcu
