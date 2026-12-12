#pragma once

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "abcu/Course.h"

namespace abcu {

/*
 * Class: RepositoryError
 * ----------------------
 * Thrown by a repository when the storage itself fails, for example a database that is
 * locked, full, corrupt, or cannot be opened. It is not used when a rule rejects a call;
 * those calls return false.
 */
class RepositoryError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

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
 *  - a call that a rule rejects returns false; a call that cannot be carried out because
 *    the storage failed throws RepositoryError
 *
 * The repository only has to enforce unique course numbers. An implementation may enforce
 * more: the in-memory version also requires that the course's partition is in
 * Course::partitionList so it can be sorted, and the SQLite version also requires that
 * every prerequisite is a stored course and that a course that is another course's
 * prerequisite is not removed. The format and prerequisite rules that apply to every
 * implementation are handled by Validator and CatalogService.
 */
class CourseRepository {
public:
    virtual ~CourseRepository() = default;

    virtual bool insert(const Course& course) = 0;                      // Adds a course; false if the number already exists (or the course breaks a rule of the implementation)
    virtual bool update(const Course& course) = 0;                      // Replaces the course with the same number; false if not found
    virtual bool remove(const std::string& courseNumber) = 0;           // Removes a course; false if not found
    virtual std::optional<Course> find(const std::string& courseNumber) const = 0;  // Finds a course by number
    virtual std::vector<Course> listAll() const = 0;                    // Returns all courses ordered by course number

    // Returns the number of every course that has courseNumber as a direct prerequisite
    virtual std::vector<std::string> findDependents(const std::string& courseNumber) const = 0;

    // Returns every course that must be taken before courseNumber, directly or indirectly,
    // sorted by course number and without the course itself. Nothing if the course does not exist.
    virtual std::optional<std::vector<std::string>> prerequisiteChain(const std::string& courseNumber) const = 0;

    // Replaces all courses at once; false (with nothing changed) if the batch has a duplicate course number
    virtual bool replaceAll(const std::vector<Course>& courses) = 0;

    virtual std::size_t size() const = 0;                               // Returns the number of courses
};

}  // namespace abcu
