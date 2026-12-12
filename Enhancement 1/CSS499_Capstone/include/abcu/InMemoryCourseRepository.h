#pragma once

#include <vector>

#include "abcu/CourseRepository.h"

namespace abcu {

/*
 * Class: InMemoryCourseRepository
 * -------------------------------
 * Stores courses in a vector that is always sorted by course number.
 *
 *  - find: O(log n), binary search
 *  - insert and remove: O(log n) to locate the position, then O(n) to shift elements
 *  - replaceAll: one O(n log n) sort for the whole batch
 *
 * This is a simple container behind the CourseRepository interface so it can be
 * replaced by a different data structure later without changing the other classes.
 */
class InMemoryCourseRepository : public CourseRepository {
public:
    bool insert(const Course& course) override;
    bool update(const Course& course) override;
    bool remove(const std::string& courseNumber) override;
    std::optional<Course> find(const std::string& courseNumber) const override;
    std::vector<Course> listAll() const override;
    std::vector<std::string> findDependents(const std::string& courseNumber) const override;
    bool replaceAll(const std::vector<Course>& courses) override;
    std::size_t size() const override { return courses_.size(); }

private:
    // Returns the first course whose number is not less than courseNumber
    std::vector<Course>::iterator lowerBound(const std::string& courseNumber);
    std::vector<Course>::const_iterator lowerBound(const std::string& courseNumber) const;

    std::vector<Course> courses_;  // sorted by course number, numbers are unique
};

}  // namespace abcu
