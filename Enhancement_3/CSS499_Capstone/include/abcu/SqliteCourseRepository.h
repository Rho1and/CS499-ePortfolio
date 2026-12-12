#pragma once

#include <memory>
#include <string>

#include "abcu/CourseRepository.h"

namespace abcu {

/*
 * Class: SqliteCourseRepository
 * -----------------------------
 * Stores the courses in a SQLite database, so the catalog is kept between runs. The
 * constructor opens the file (creating it if needed) and sets up the schema.
 *
 * Schema (version 1), two tables with a many-to-many link between courses:
 *   courses(course_number PRIMARY KEY, course_name NOT NULL)
 *   prerequisites(course_number, prereq_number, position,
 *                 PRIMARY KEY (course_number, prereq_number))
 *   index on prerequisites(prereq_number)
 * Both tables are WITHOUT ROWID, so each table is stored as one B-tree ordered by its
 * primary key, and STRICT, so a column only accepts its declared type. The database
 * itself rejects:
 *  - a course number that is not four capital letters then three digits
 *  - a duplicate course number, or a duplicate prerequisite link
 *  - a prerequisite that is not a stored course (foreign key)
 *  - a course that lists itself as a prerequisite (check)
 *  - removing a course that is another course's prerequisite (foreign key, RESTRICT)
 * Removing a course also removes its own prerequisite links (ON DELETE CASCADE).
 * These rules hold for anything that writes to the file, not only this class.
 *
 * Every statement is prepared once and reused, and every value is passed as a bound
 * parameter. No text from a course or from the user is ever placed in the SQL itself.
 * Each change runs in one transaction, so a failed call leaves the database as it was.
 *
 * Costs, with n courses, d dependents, m courses in a chain:
 *  - insert, update, remove, find: O(log n)
 *  - listAll: O(n); the courses are read in the order they are stored, so only each course's
 *    few prerequisites are put in order
 *  - findDependents: O(log n + d), using the index on prereq_number
 *  - prerequisiteChain: one recursive query, about O(m log n), run inside the database
 *  - replaceAll: one transaction of inserts, O(n log n) in the database
 *
 * Errors: a call that a rule rejects returns false. A storage failure (the file cannot be
 * opened or written, is locked, is full or corrupt, or is not a course database) throws
 * RepositoryError.
 *
 * Use ":memory:" as the path for a database that lives only as long as the object.
 * Not safe for use from several threads at once.
 */
class SqliteCourseRepository : public CourseRepository {
public:
    /*
     * Parameters:
     *  - path: the database file, or ":memory:"
     *  - busyTimeoutMs: how long to wait for another program that has the file locked
     */
    explicit SqliteCourseRepository(const std::string& path, int busyTimeoutMs = 3000);
    ~SqliteCourseRepository() override;

    SqliteCourseRepository(const SqliteCourseRepository&) = delete;
    SqliteCourseRepository& operator=(const SqliteCourseRepository&) = delete;

    bool insert(const Course& course) override;
    bool update(const Course& course) override;
    bool remove(const std::string& courseNumber) override;
    std::optional<Course> find(const std::string& courseNumber) const override;
    std::vector<Course> listAll() const override;
    std::vector<std::string> findDependents(const std::string& courseNumber) const override;
    std::optional<std::vector<std::string>> prerequisiteChain(const std::string& courseNumber) const override;
    bool replaceAll(const std::vector<Course>& courses) override;
    std::size_t size() const override;

private:
    class Impl;                  // holds the connection and the prepared statements
    std::unique_ptr<Impl> impl_;
};

}  // namespace abcu
