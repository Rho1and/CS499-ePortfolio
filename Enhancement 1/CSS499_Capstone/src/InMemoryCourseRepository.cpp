#include "abcu/InMemoryCourseRepository.h"

#include <algorithm>

namespace abcu {

namespace {
// Comparison used by the binary search
bool numberLess(const Course& course, const std::string& number) {
    return course.getCourseNumber() < number;
}
}  // namespace

// Binary search for the first course whose number is not less than courseNumber
std::vector<Course>::iterator InMemoryCourseRepository::lowerBound(const std::string& courseNumber) {
    return std::lower_bound(courses_.begin(), courses_.end(), courseNumber, numberLess);
}

std::vector<Course>::const_iterator InMemoryCourseRepository::lowerBound(const std::string& courseNumber) const {
    return std::lower_bound(courses_.begin(), courses_.end(), courseNumber, numberLess);
}

// Adds a course in sorted position; returns false if the number already exists
bool InMemoryCourseRepository::insert(const Course& course) {
    auto it = lowerBound(course.getCourseNumber());
    if (it != courses_.end() && it->getCourseNumber() == course.getCourseNumber()) return false;
    courses_.insert(it, course);
    return true;
}

// Replaces the course with the same number; returns false if it does not exist
bool InMemoryCourseRepository::update(const Course& course) {
    auto it = lowerBound(course.getCourseNumber());
    if (it == courses_.end() || it->getCourseNumber() != course.getCourseNumber()) return false;
    *it = course;
    return true;
}

// Removes a course by number if it exists
bool InMemoryCourseRepository::remove(const std::string& courseNumber) {
    auto it = lowerBound(courseNumber);
    if (it == courses_.end() || it->getCourseNumber() != courseNumber) return false;
    courses_.erase(it);
    return true;
}

// Returns the course matching the given number, or nothing if not found
std::optional<Course> InMemoryCourseRepository::find(const std::string& courseNumber) const {
    auto it = lowerBound(courseNumber);
    if (it == courses_.end() || it->getCourseNumber() != courseNumber) return std::nullopt;
    return *it;
}

// Returns all courses, already in course number order
std::vector<Course> InMemoryCourseRepository::listAll() const {
    return courses_;
}

// Returns the number of every course that lists courseNumber as a prerequisite
std::vector<std::string> InMemoryCourseRepository::findDependents(const std::string& courseNumber) const {
    std::vector<std::string> dependents;
    for (const Course& course : courses_) {
        const auto& prereqs = course.getPrerequisites();
        if (std::find(prereqs.begin(), prereqs.end(), courseNumber) != prereqs.end()) {
            dependents.push_back(course.getCourseNumber());
        }
    }
    return dependents;
}

/*
 * Method: replaceAll
 * ------------------
 * Replaces every stored course with the given batch. The batch is sorted and checked
 * on the side and only swapped in if it is valid, so a rejected batch never leaves
 * the stored courses partly replaced.
 *
 * Parameters:
 *  - courses: the new courses, in any order
 *
 * Returns:
 *  - true if the courses were replaced, false if the batch has a duplicate course number
 */
bool InMemoryCourseRepository::replaceAll(const std::vector<Course>& courses) {
    std::vector<Course> sorted = courses;
    std::sort(sorted.begin(), sorted.end());

    // after sorting, duplicate course numbers are next to each other
    const bool hasDuplicate = std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end();
    if (hasDuplicate) return false;

    courses_ = std::move(sorted);
    return true;
}

}  // namespace abcu
