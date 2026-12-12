#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "abcu/Course.h"

namespace abcu {

/*
 * Class: CourseRepository
 * -----------------------
 * Interface for storing courses. CatalogService only uses this interface, so the way
 * courses are stored can change without changing the service or the menu.
 *
 * Every implementation must follow these rules:
 *  - course numbers are unique
 *  - listAll returns courses ordered by course number
 *  - a call that fails leaves the stored courses unchanged
 *
 * The repository only enforces unique course numbers and, for the in-memory version, that
 * the course's partition is in Course::partitionList so it can be sorted. The format and
 * prerequisite rules are handled by Validator and CatalogService.
 */
class CourseRepository {
public:
    virtual ~CourseRepository() = default;

    virtual bool insert(const Course& course) = 0;                      // Adds a course; false if the number already exists (or has no partition)
    virtual bool update(const Course& course) = 0;                      // Replaces the course with the same number; false if not found
    virtual bool remove(const std::string& courseNumber) = 0;           // Removes a course; false if not found
    virtual std::optional<Course> find(const std::string& courseNumber) const = 0;  // Finds a course by number
    virtual std::vector<Course> listAll() const = 0;                    // Returns all courses ordered by course number

    // Returns the number of every course that has courseNumber as a direct prerequisite
    virtual std::vector<std::string> findDependents(const std::string& courseNumber) const = 0;

    // Replaces all courses at once; false (with nothing changed) if the batch has a duplicate course number
    virtual bool replaceAll(const std::vector<Course>& courses) = 0;

    virtual std::size_t size() const = 0;                               // Returns the number of courses
};

}  // namespace abcu
