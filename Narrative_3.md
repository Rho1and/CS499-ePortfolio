---
title: "Enhancement Three: Databases"
---

{% include nav.html %}

# Enhancement Three: Databases

Chris Helm  
Southern New Hampshire University  
CSS499 Computer Science Capstone  
Ramsey Kraya  
December 5, 2026

**Code:** [Enhancement 3 source]({{ site.github.repository_url }}/tree/main/Enhancement_3/CSS499_Capstone) · **Word version:** [Download (.docx)](Word_Documents/Helm%20Christopher%20Narrative%203.docx)

## The Artifact

The artifact is the ABCU course advising program from CS 300. It is a C++ console application that loads a course catalog from a CSV file, validates it, lists the courses in order, looks one up, adds, edits and removes courses, and prints every prerequisite of a course. This milestone starts from the Enhancement Two version, where a CourseRepository interface separates storage from the rest of the program. This enhancement adds a SQLite repository behind that same interface and makes it the program’s storage.

## Inclusion Justification and Improvements

I chose this artifact because it kept nothing between runs. The catalog was reloaded from the CSV file every time the program started, and any course added, edited or removed was gone when the program closed. The enhancement is SqliteCourseRepository, which stores the catalog in a database file. The service and menu code did not change to use it. main chooses the repository, and the default file is abcu\_courses.db. The components that show the databases work are:

- **Schema:** two tables, courses and prerequisites, both STRICT and WITHOUT ROWID. A check rejects a course number that does not match the format. Prerequisites use a composite primary key, so a link cannot repeat, and a check rejects a course that lists itself. Foreign keys remove a course’s own links when the course is removed, and refuse to remove a course that another course requires. A position column keeps the prerequisites in the order the file lists them. An index on the prerequisite column lets the database find the courses that depend on a given course without scanning the table, which I confirmed with EXPLAIN QUERY PLAN. The schema version is stored in PRAGMA user\_version, and the program refuses a file that is not its own or that is a newer version.
- **Import:** replaceAll loads a file in one transaction. It clears both tables, adds every course, then adds every link. If anything is rejected, the transaction rolls back and the previous catalog is untouched. When the catalog already has courses, the menu asks for confirmation before a load replaces them.
- **Prepared statements:** all 13 statements are prepared once, and every value is bound as a parameter, so course text never becomes part of the SQL. A test stores SQL injection text and reads it back as plain data.
- **Recursive query:** prerequisiteChain returns every direct and indirect prerequisite of a course in one query. UNION removes repeats and ends a loop. The cycle check used when a course is edited calls it.
- **Errors:** a rule that rejects a request, such as a duplicate course, still returns false. A storage failure, such as a locked or corrupt file, throws RepositoryError, and the service reports it as a storage failure.
- **SQLite:** version 3.54.1 is included as source in third\_party/sqlite and built with the project, so nothing has to be installed. It is built with SQLITE\_DQS=0, SQLITE\_OMIT\_LOAD\_EXTENSION, and foreign keys on by default.

The same contract tests now run against three repositories: the in-memory one, a plain map used as a reference, and SQLite. A randomized test applies 3,000 add, edit and remove operations to the in-memory and SQLite repositories through the service and requires identical results. Other tests cover reopening a database, refusing bad files, constraints checked through a second connection that bypasses the program, rollback, a 27,040-course batch, a prerequisite chain 5,000 deep, loops, and a locked database. The suite grew from 120 to 159 tests and passes under GCC, under Clang, and with AddressSanitizer and UndefinedBehaviorSanitizer.

## Course Outcomes

- Outcome 4 (well-founded techniques and tools): met. The schema enforces its own rules, the import is one transaction, statements are prepared, and the tests, CMake build and sanitizer runs cover the persistence layer.
- Outcome 5 (security mindset): met for the database layer, not for the file. Values are bound as parameters, hostile text is stored as plain data, and a second connection that writes straight to the file is stopped by the constraints. SQLite is built without extension loading. The database file is not encrypted and has no access control, so anyone who can open it can read or change it.
- Outcome 2 (communication): met for written work. The code comments, the changelog and this narrative explain the design to a reader who has not seen it. The oral part comes from the code review video.

## Reflection

Several things took work. A STRICT table converts a number placed in a text column instead of rejecting it, so the constraint test uses a binary value, which is rejected. Foreign keys set the order of a reload: the prerequisite links have to be cleared before the courses, and every course has to be added before any link, because a course that is a prerequisite cannot be removed and a link cannot point at a missing course. A junction table sorted by its key lists a course’s prerequisites in a different order than the file did, so the position column stores the file’s order. Error handling needed a split. Before the database, a failed insert could only mean a rule had rejected it. With a database it can also mean a locked or corrupt file, so a rule rejection returns false and a storage failure throws. A test locks the database through a second connection to confirm the program reports a storage failure and not a duplicate course.

Two limits remain. The database file is not encrypted, as noted under Outcome 5. The prerequisite model also has no “or” option: some courses accept one of several alternatives, and the schema stores only required prerequisites. That is a later change to the course advisor.
