#include "abcu/SqliteCourseRepository.h"

#include <sqlite3.h>

#include <optional>
#include <utility>

#include "abcu/Text.h"

namespace abcu {

namespace {

constexpr int kSchemaVersion = 1;

// The schema is fixed text with no values in it. The primary keys and the foreign key
// give every lookup an index; the checks and foreign keys keep bad data out of the file.
constexpr const char* kSchemaSql =
    "CREATE TABLE courses ("
    "  course_number TEXT NOT NULL PRIMARY KEY"
    "    CHECK (course_number GLOB '[A-Z][A-Z][A-Z][A-Z][0-9][0-9][0-9]'),"
    "  course_name   TEXT NOT NULL CHECK (length(course_name) > 0)"
    ") STRICT, WITHOUT ROWID;"
    "CREATE TABLE prerequisites ("
    "  course_number TEXT NOT NULL REFERENCES courses (course_number) ON DELETE CASCADE,"
    "  prereq_number TEXT NOT NULL REFERENCES courses (course_number) ON DELETE RESTRICT,"
    "  position      INTEGER NOT NULL CHECK (position >= 0),"
    "  PRIMARY KEY (course_number, prereq_number),"
    "  CHECK (course_number <> prereq_number)"
    ") STRICT, WITHOUT ROWID;"
    "CREATE INDEX prerequisites_by_prereq ON prerequisites (prereq_number);";

// Raised inside this file when a constraint rejects a statement; the public methods turn it into false
struct ConstraintViolation {};

// Throws ConstraintViolation for a rejected statement and RepositoryError for any other failure
[[noreturn]] void throwError(sqlite3* db, int code, const std::string& what) {
    if ((code & 0xff) == SQLITE_CONSTRAINT) throw ConstraintViolation{};
    throw RepositoryError(what + ": " + sqlite3_errmsg(db));
}

// Runs fixed SQL text that has no parameters and returns no rows
void execute(sqlite3* db, const char* sql) {
    const int code = sqlite3_exec(db, sql, nullptr, nullptr, nullptr);
    if (code != SQLITE_OK) throwError(db, code, "database error");
}

/*
 * Function: queryInt
 * ------------------
 * Runs fixed SQL text that returns one integer, such as a PRAGMA or a count.
 */
long long queryInt(sqlite3* db, const char* sql) {
    sqlite3_stmt* statement = nullptr;
    int code = sqlite3_prepare_v2(db, sql, -1, &statement, nullptr);
    if (code != SQLITE_OK) throwError(db, code, "database error");
    code = sqlite3_step(statement);
    const long long value = code == SQLITE_ROW ? sqlite3_column_int64(statement, 0) : 0;
    sqlite3_finalize(statement);
    if (code != SQLITE_ROW) throwError(db, code, "database error");
    return value;
}

/*
 * Class: Transaction
 * ------------------
 * One write transaction. BEGIN IMMEDIATE takes the write lock at the start, so the
 * transaction cannot fail later because another program wrote first. It is rolled back
 * when the object goes away unless commit() succeeded, including when an error is thrown.
 */
class Transaction {
public:
    explicit Transaction(sqlite3* db) : db_(db) { execute(db_, "BEGIN IMMEDIATE"); }
    ~Transaction() {
        if (!finished_) sqlite3_exec(db_, "ROLLBACK", nullptr, nullptr, nullptr);
    }
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    void commit() {
        execute(db_, "COMMIT");
        finished_ = true;
    }

private:
    sqlite3* db_;
    bool finished_ = false;
};

/*
 * Class: Database
 * ---------------
 * Owns the connection. Opening it turns on foreign keys, locks down the connection against
 * statements that could damage the file, and checks the schema: an empty file gets the
 * schema, a file with this schema is used as it is, and any other file is refused.
 */
class Database {
public:
    Database(const std::string& path, int busyTimeoutMs) {
        const int code = sqlite3_open_v2(path.c_str(), &db_, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
        if (code != SQLITE_OK) {
            const std::string reason = db_ ? sqlite3_errmsg(db_) : "out of memory";
            sqlite3_close(db_);
            throw RepositoryError("could not open the database '" + text::sanitizeForDisplay(path) + "': " + reason);
        }
        try {
            prepareConnection(busyTimeoutMs);
            prepareSchema();
        } catch (const RepositoryError& error) {
            sqlite3_close(db_);
            throw RepositoryError("could not use the database '" + text::sanitizeForDisplay(path) + "': " + error.what());
        }
    }
    ~Database() { sqlite3_close(db_); }
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    sqlite3* get() const noexcept { return db_; }
    int changes() const noexcept { return sqlite3_changes(db_); }  // rows changed by the last INSERT, UPDATE or DELETE

private:
    void prepareConnection(int busyTimeoutMs) {
        sqlite3_busy_timeout(db_, busyTimeoutMs);
        sqlite3_db_config(db_, SQLITE_DBCONFIG_DEFENSIVE, 1, static_cast<int*>(nullptr));
        execute(db_, "PRAGMA foreign_keys = ON");
        // a build of SQLite without foreign keys would ignore the pragma, and the schema depends on them
        if (queryInt(db_, "PRAGMA foreign_keys") != 1) throw RepositoryError("foreign keys are not available");
    }

    // The check and the creation share one transaction, so two programs starting at once cannot both create the schema
    void prepareSchema() {
        Transaction transaction(db_);
        const long long version = queryInt(db_, "PRAGMA user_version");
        if (version > kSchemaVersion) {
            throw RepositoryError("it was made by a newer version of this program (schema version " +
                                  std::to_string(version) + ")");
        }
        if (version == 0) {
            if (queryInt(db_, "SELECT count(*) FROM sqlite_schema") > 0) {
                throw RepositoryError("it is a database, but not a course database");
            }
            execute(db_, kSchemaSql);
            execute(db_, ("PRAGMA user_version = " + std::to_string(kSchemaVersion)).c_str());
        }
        transaction.commit();
    }

    sqlite3* db_ = nullptr;
};

/*
 * Class: Statement
 * ----------------
 * A prepared statement. It is compiled once from fixed SQL text and used many times:
 * bind the values, call step() for each row, then reset(). Values are only ever bound,
 * never placed in the text.
 */
class Statement {
public:
    Statement(sqlite3* db, const char* sql) : db_(db) {
        const int code = sqlite3_prepare_v3(db_, sql, -1, SQLITE_PREPARE_PERSISTENT, &statement_, nullptr);
        if (code != SQLITE_OK) throwError(db_, code, "could not prepare a statement");
    }
    ~Statement() { sqlite3_finalize(statement_); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    void bind(int index, const std::string& value) {
        const int code = sqlite3_bind_text64(statement_, index, value.data(), value.size(), SQLITE_TRANSIENT, SQLITE_UTF8);
        if (code != SQLITE_OK) throwError(db_, code, "could not bind a value");
    }
    void bind(int index, int value) {
        const int code = sqlite3_bind_int(statement_, index, value);
        if (code != SQLITE_OK) throwError(db_, code, "could not bind a value");
    }

    // Runs to the next row; true if there is a row, false when the statement is finished
    bool step() {
        const int code = sqlite3_step(statement_);
        if (code == SQLITE_ROW) return true;
        if (code == SQLITE_DONE) return false;
        throwError(db_, code, "database error");
    }

    std::string text(int column) const {
        const unsigned char* bytes = sqlite3_column_text(statement_, column);
        const int size = sqlite3_column_bytes(statement_, column);
        return bytes ? std::string(reinterpret_cast<const char*>(bytes), static_cast<std::size_t>(size)) : std::string();
    }
    bool isNull(int column) const { return sqlite3_column_type(statement_, column) == SQLITE_NULL; }
    long long integer(int column) const { return sqlite3_column_int64(statement_, column); }

    void reset() {
        sqlite3_reset(statement_);
        sqlite3_clear_bindings(statement_);
    }

private:
    sqlite3* db_;
    sqlite3_stmt* statement_ = nullptr;
};

// Resets a statement when the scope ends, including when an error is thrown, so it is never left half-run
class Run {
public:
    explicit Run(Statement& statement) : statement_(statement) {}
    ~Run() { statement_.reset(); }
    Run(const Run&) = delete;
    Run& operator=(const Run&) = delete;

private:
    Statement& statement_;
};

}  // namespace

/*
 * Class: SqliteCourseRepository::Impl
 * -----------------------------------
 * The connection and every prepared statement. The database is declared first so it is
 * closed last, after the statements have been finalized.
 */
class SqliteCourseRepository::Impl {
public:
    Impl(const std::string& path, int busyTimeoutMs)
        : db(path, busyTimeoutMs),
          selectCourse(db.get(),
                       "SELECT c.course_name, p.prereq_number FROM courses c "
                       "LEFT JOIN prerequisites p ON p.course_number = c.course_number "
                       "WHERE c.course_number = ?1 ORDER BY p.position"),
          selectAll(db.get(),
                    "SELECT c.course_number, c.course_name, p.prereq_number FROM courses c "
                    "LEFT JOIN prerequisites p ON p.course_number = c.course_number "
                    "ORDER BY c.course_number, p.position"),
          selectDependents(db.get(),
                           "SELECT course_number FROM prerequisites WHERE prereq_number = ?1 ORDER BY course_number"),
          courseExists(db.get(), "SELECT 1 FROM courses WHERE course_number = ?1"),
          selectChain(db.get(),
                      "WITH RECURSIVE chain(n) AS ("
                      "  SELECT prereq_number FROM prerequisites WHERE course_number = ?1"
                      "  UNION"
                      "  SELECT p.prereq_number FROM prerequisites p JOIN chain ON p.course_number = chain.n"
                      ") SELECT n FROM chain WHERE n <> ?1 ORDER BY n"),
          countCourses(db.get(), "SELECT count(*) FROM courses"),
          insertCourse(db.get(), "INSERT INTO courses (course_number, course_name) VALUES (?1, ?2)"),
          insertPrerequisite(db.get(),
                             "INSERT INTO prerequisites (course_number, prereq_number, position) VALUES (?1, ?2, ?3)"),
          updateName(db.get(), "UPDATE courses SET course_name = ?2 WHERE course_number = ?1"),
          deletePrerequisitesOf(db.get(), "DELETE FROM prerequisites WHERE course_number = ?1"),
          deleteCourse(db.get(), "DELETE FROM courses WHERE course_number = ?1"),
          deleteAllPrerequisites(db.get(), "DELETE FROM prerequisites"),
          deleteAllCourses(db.get(), "DELETE FROM courses") {}

    // Adds the course row
    void addCourse(const Course& course) {
        Run run(insertCourse);
        insertCourse.bind(1, course.getCourseNumber());
        insertCourse.bind(2, course.getCourseName());
        insertCourse.step();
    }

    // Adds a link for each prerequisite of the course, remembering the order they were listed in
    void addPrerequisites(const Course& course) {
        int position = 0;
        for (const std::string& prerequisite : course.getPrerequisites()) {
            Run run(insertPrerequisite);
            insertPrerequisite.bind(1, course.getCourseNumber());
            insertPrerequisite.bind(2, prerequisite);
            insertPrerequisite.bind(3, position++);
            insertPrerequisite.step();
        }
    }

    Database db;
    Statement selectCourse;
    Statement selectAll;
    Statement selectDependents;
    Statement courseExists;
    Statement selectChain;
    Statement countCourses;
    Statement insertCourse;
    Statement insertPrerequisite;
    Statement updateName;
    Statement deletePrerequisitesOf;
    Statement deleteCourse;
    Statement deleteAllPrerequisites;
    Statement deleteAllCourses;
};

SqliteCourseRepository::SqliteCourseRepository(const std::string& path, int busyTimeoutMs)
    : impl_(std::make_unique<Impl>(path, busyTimeoutMs)) {}

SqliteCourseRepository::~SqliteCourseRepository() = default;

// Adds a course and its prerequisite links; returns false if the database rejects them
bool SqliteCourseRepository::insert(const Course& course) {
    Impl& m = *impl_;
    try {
        Transaction transaction(m.db.get());
        m.addCourse(course);
        m.addPrerequisites(course);
        transaction.commit();
        return true;
    } catch (const ConstraintViolation&) {
        return false;  // the transaction was rolled back as the error left its scope
    }
}

// Replaces the name and the prerequisite links of an existing course
bool SqliteCourseRepository::update(const Course& course) {
    Impl& m = *impl_;
    try {
        Transaction transaction(m.db.get());
        {
            Run run(m.updateName);
            m.updateName.bind(1, course.getCourseNumber());
            m.updateName.bind(2, course.getCourseName());
            m.updateName.step();
        }
        if (m.db.changes() == 0) return false;  // no such course; nothing was changed
        {
            Run run(m.deletePrerequisitesOf);
            m.deletePrerequisitesOf.bind(1, course.getCourseNumber());
            m.deletePrerequisitesOf.step();
        }
        m.addPrerequisites(course);
        transaction.commit();
        return true;
    } catch (const ConstraintViolation&) {
        return false;
    }
}

// Removes a course and its own prerequisite links; false if it does not exist or is another course's prerequisite
bool SqliteCourseRepository::remove(const std::string& courseNumber) {
    Impl& m = *impl_;
    try {
        Run run(m.deleteCourse);  // one statement is atomic by itself, including the cascade
        m.deleteCourse.bind(1, courseNumber);
        m.deleteCourse.step();
        return m.db.changes() > 0;
    } catch (const ConstraintViolation&) {
        return false;
    }
}

// Returns the course matching the given number, or nothing if not found
std::optional<Course> SqliteCourseRepository::find(const std::string& courseNumber) const {
    Impl& m = *impl_;
    Run run(m.selectCourse);
    m.selectCourse.bind(1, courseNumber);
    if (!m.selectCourse.step()) return std::nullopt;

    // one row for each prerequisite, or one row with no prerequisite
    const std::string name = m.selectCourse.text(0);
    std::vector<std::string> prerequisites;
    do {
        if (!m.selectCourse.isNull(1)) prerequisites.push_back(m.selectCourse.text(1));
    } while (m.selectCourse.step());
    return Course(courseNumber, name, std::move(prerequisites));
}

// Returns all courses in course number order; the query reads them in the order they are stored
std::vector<Course> SqliteCourseRepository::listAll() const {
    Impl& m = *impl_;
    Run run(m.selectAll);

    std::vector<Course> courses;
    std::string number;
    std::string name;
    std::vector<std::string> prerequisites;
    bool haveCourse = false;
    while (m.selectAll.step()) {
        // rows for one course are next to each other, one for each prerequisite
        std::string rowNumber = m.selectAll.text(0);
        if (!haveCourse || rowNumber != number) {
            if (haveCourse) courses.emplace_back(std::move(number), std::move(name), std::move(prerequisites));
            number = std::move(rowNumber);
            name = m.selectAll.text(1);
            prerequisites.clear();
            haveCourse = true;
        }
        if (!m.selectAll.isNull(2)) prerequisites.push_back(m.selectAll.text(2));
    }
    if (haveCourse) courses.emplace_back(std::move(number), std::move(name), std::move(prerequisites));
    return courses;
}

// Returns the number of every course that lists courseNumber as a prerequisite, in order
std::vector<std::string> SqliteCourseRepository::findDependents(const std::string& courseNumber) const {
    Impl& m = *impl_;
    Run run(m.selectDependents);
    m.selectDependents.bind(1, courseNumber);
    std::vector<std::string> dependents;
    while (m.selectDependents.step()) dependents.push_back(m.selectDependents.text(0));
    return dependents;
}

/*
 * Method: prerequisiteChain
 * -------------------------
 * Collects every course that must be taken before the given course with one recursive
 * query. The query starts from the course's own prerequisites and keeps adding the
 * prerequisites of what it has found. It combines the steps with UNION, which drops
 * a course already found, so a course shared by several paths appears once and a loop in
 * the data cannot make the query run forever. The database does all of the walking, so
 * the program does not make one query for every course in the chain.
 *
 * Parameters:
 *  - courseNumber: the course to start from
 *
 * Returns:
 *  - the course numbers in sorted order, or nothing if the course does not exist
 */
std::optional<std::vector<std::string>> SqliteCourseRepository::prerequisiteChain(const std::string& courseNumber) const {
    Impl& m = *impl_;
    {
        Run run(m.courseExists);
        m.courseExists.bind(1, courseNumber);
        if (!m.courseExists.step()) return std::nullopt;
    }
    Run run(m.selectChain);
    m.selectChain.bind(1, courseNumber);
    std::vector<std::string> chain;
    while (m.selectChain.step()) chain.push_back(m.selectChain.text(0));
    return chain;
}

/*
 * Method: replaceAll
 * ------------------
 * Replaces every stored course with the given batch in one transaction. All courses are
 * added before any prerequisite link, so the order of the courses in the batch does not
 * matter. If anything is rejected, such as a duplicate course number, a number in the wrong
 * format, or a prerequisite that is not in the batch, the transaction is rolled back and the
 * stored catalog is unchanged.
 *
 * Parameters:
 *  - courses: the new courses, in any order
 *
 * Returns:
 *  - true if the courses were replaced, false if the database rejected the batch
 */
bool SqliteCourseRepository::replaceAll(const std::vector<Course>& courses) {
    Impl& m = *impl_;
    try {
        Transaction transaction(m.db.get());
        {
            // the links go first, since a course that is a prerequisite cannot be deleted
            Run run(m.deleteAllPrerequisites);
            m.deleteAllPrerequisites.step();
        }
        {
            Run run(m.deleteAllCourses);
            m.deleteAllCourses.step();
        }
        for (const Course& course : courses) m.addCourse(course);
        for (const Course& course : courses) m.addPrerequisites(course);
        transaction.commit();
        return true;
    } catch (const ConstraintViolation&) {
        return false;
    }
}

// Returns the number of stored courses
std::size_t SqliteCourseRepository::size() const {
    Impl& m = *impl_;
    Run run(m.countCourses);
    m.countCourses.step();
    return static_cast<std::size_t>(m.countCourses.integer(0));
}

}  // namespace abcu
