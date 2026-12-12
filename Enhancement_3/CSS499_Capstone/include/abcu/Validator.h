#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "abcu/CourseRepository.h"
#include "abcu/CsvParser.h"

namespace abcu {

// Limits on what a file or the console can make the program store
constexpr std::size_t kMaxNameLength = 100;
constexpr std::size_t kMaxPrerequisites = 16;

/*
 * Validator
 * ---------
 * All of the rules for what makes a valid course are here, so a line from a CSV file and
 * a course typed at the console are checked the same way. Each function returns a list
 * of error messages, and an empty list means the data is valid.
 */

/*
 * Function: validateCourseFields
 * ------------------------------
 * Checks one course by itself: the course number format, a name that is not empty or too
 * long and has no control characters, the number of prerequisites and their format, no
 * repeated prerequisites, and no course listing itself as a prerequisite.
 *
 * Parameters:
 *  - course: the course to check
 *
 * Returns:
 *  - the error messages, empty if the course is valid
 */
std::vector<std::string> validateCourseFields(const Course& course);

/*
 * Function: validateCatalog
 * -------------------------
 * Checks a group of courses that are about to be loaded together:
 *  1. each course passes validateCourseFields
 *  2. no course number appears twice
 *  3. every prerequisite is one of the courses in the group
 *  4. the prerequisites do not form a cycle
 * Steps 3 and 4 are skipped if steps 1 or 2 found errors, since they would only add
 * errors caused by the first ones. Stops after kMaxReportedErrors messages.
 *
 * Parameters:
 *  - entries: the courses with their line numbers
 *  - checkReferences: false to skip steps 3 and 4
 *
 * Returns:
 *  - the error messages, empty if the courses are valid
 */
std::vector<std::string> validateCatalog(const std::vector<CatalogEntry>& entries,
                                         bool checkReferences = true);

/*
 * Function: wouldCreateCycle
 * --------------------------
 * Checks whether giving a course these prerequisites would create a cycle, meaning the
 * course can be reached by following prerequisites down from one of the new ones.
 * Asks the repository for the prerequisite chain of each new prerequisite, so a database
 * answers it with one query for each and does not have to be read course by course.
 *
 * Parameters:
 *  - repo: the stored courses
 *  - number: the course that is being changed
 *  - prereqs: the prerequisites it would have
 *
 * Returns:
 *  - true if a cycle would be created
 */
bool wouldCreateCycle(const CourseRepository& repo, const std::string& number,
                      const std::vector<std::string>& prereqs);

}  // namespace abcu
