#include "abcu/InMemoryCourseRepository.h"

#include <algorithm>

namespace abcu {

// Adds a course; returns false if the number already exists or the course cannot be sorted
bool InMemoryCourseRepository::insert(const Course& course) {
    if (!sorter_.hasPartition(course.partition)) return false;
    return courses_.emplace(course.getCourseNumber(), course).second;
}

// Replaces the course with the same number; returns false if it does not exist
bool InMemoryCourseRepository::update(const Course& course) {
    auto found = courses_.find(course.getCourseNumber());
    if (found == courses_.end()) return false;
    found->second = course;
    return true;
}

// Removes a course by number if it exists
bool InMemoryCourseRepository::remove(const std::string& courseNumber) {
    return courses_.erase(courseNumber) > 0;
}

// Returns the course matching the given number, or nothing if not found
std::optional<Course> InMemoryCourseRepository::find(const std::string& courseNumber) const {
    const auto found = courses_.find(courseNumber);
    if (found == courses_.end()) return std::nullopt;
    return found->second;
}

// Returns all courses in course number order
std::vector<Course> InMemoryCourseRepository::listAll() const {
    std::vector<Course> unsorted;
    unsorted.reserve(courses_.size());
    for (const auto& entry : courses_) unsorted.push_back(entry.second);
    return sorter_.sort(std::move(unsorted));
}

// Returns the number of every course that lists courseNumber as a prerequisite, in order
std::vector<std::string> InMemoryCourseRepository::findDependents(const std::string& courseNumber) const {
    std::vector<std::string> dependents;
    for (const auto& entry : courses_) {
        const auto& prereqs = entry.second.getPrerequisites();
        if (std::find(prereqs.begin(), prereqs.end(), courseNumber) != prereqs.end()) {
            dependents.push_back(entry.first);
        }
    }
    std::sort(dependents.begin(), dependents.end());  // a short list, so the ordinary sort is enough
    return dependents;
}

/*
 * Method: replaceAll
 * ------------------
 * Replaces every stored course with the given batch. The batch is built into a new table
 * on the side and only swapped in if it is acceptable, so a rejected batch never leaves
 * the stored courses partly replaced.
 *
 * Parameters:
 *  - courses: the new courses, in any order
 *
 * Returns:
 *  - true if the courses were replaced, false if the batch has a duplicate course number
 *    or a course that cannot be sorted
 */
bool InMemoryCourseRepository::replaceAll(const std::vector<Course>& courses) {
    std::unordered_map<std::string, Course> next;
    next.reserve(courses.size());
    for (const Course& course : courses) {
        if (!sorter_.hasPartition(course.partition)) return false;
        if (!next.emplace(course.getCourseNumber(), course).second) return false;
    }
    courses_ = std::move(next);
    return true;
}

}  // namespace abcu
