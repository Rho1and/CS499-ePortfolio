---
title: "Enhancement One: Software Design and Engineering"
---

{% include nav.html %}

# Enhancement One: Software Design and Engineering

Chris Helm  
Southern New Hampshire University  
CSS499 Computer Science Capstone  
Ramsey Kraya  
November 11, 2026

**Code:** [Original program]({{ site.github.repository_url }}/blob/main/Original/CSS499_Capstone/Main.cpp) · [Enhancement 1 source]({{ site.github.repository_url }}/tree/main/Enhancement_1/CSS499_Capstone) · **Word version:** [Download (.docx)](Word_Documents/Helm%20Christopher%20Narrative%201.docx)

## The Artifact

The artifact is my final project from CS 300, the ABCU course advising program. It is a C++ console program that reads a course catalog from a CSV file, keeps it sorted, and lets the user list every course or look one up along with its prerequisites. I wrote it in CS 300. As submitted it was one file, Main.cpp, 426 lines long, and the assignment fixed most of its structure: the menu options, the CSV format, and a single vector-backed list.

## Inclusion Justification and Improvements

I picked this artifact because it has very little design of my own in it. It works on the happy path, so the enhancement is where the design decisions become mine. When I replayed the problems from my code review, they all had the same cause: parsing, validation, storage and display were mixed together in one file, so nothing could be checked or changed on its own.

The enhanced version is split into layers, and each layer only talks to the one below it:

- **Menu:** reads lines and prints results. It has no catalog rules in it.
- **CatalogService:** the rules. It controls the order of parse, then validate, then store, and nothing is stored until everything has passed.
- **CsvParser and Validator:** the parser turns text into rows and nothing else. The validator holds every rule about what a valid course is, so a CSV row and a course typed at the console are held to the same standard.
- **CourseRepository:** an interface for storage, with InMemoryCourseRepository behind it. The partition-sort structure and the SQLite backend in my plan will go behind this same interface.

The parts of the artifact that show my skills most directly are these:

- **Interface-based design.** I wrote a second repository, backed by std::map, that is used only in the tests. The same six contract tests run against both implementations and both pass. That is what convinced me the interface is a real boundary and not just a header one class happens to match.
- **Automated testing and build automation.** A CMake build with strict compiler warnings, and 80 tests with 229 checks that also run clean under AddressSanitizer and UndefinedBehaviorSanitizer. Many of the tests are regressions for the original's bugs.
- **Security mindset.** Both the CSV file and the console are treated as untrusted. Lines are read with a length limit, names and prerequisite counts are bounded, error lists are capped, control characters are rejected or replaced before anything is echoed to the terminal, and an import either fully succeeds or changes nothing.
- **Expanded functionality.** Add, edit and remove courses from the menu, and a prerequisite-chain query. A course that is another course's prerequisite cannot be removed, and an edit cannot create a cycle.
- **Readable code.** Header comments state the contract and the reason for each decision, such as why reference checks wait until every line has parsed, instead of restating the code.

What I found in the original and what changed. Timings are single runs on one Linux machine and include reading the file, so treat them as a comparison of scale, not exact numbers.

- **Re-sort on every insert.** Now a binary-search insert, and an import validates everything and sorts once. Loading 8,000 courses went from 12.3 s to 0.008 s, and 1,000,000 courses load in 1.14 s.
- **Loading twice doubled every course.** An import now replaces the catalog. CSCI100 printed twice before and prints once now, with a regression test.
- **A blank name field shifted the fields.** The prerequisite became the course name ("CSCI200, CSCI100"). Every field is now validated and the bad line is reported by number.
- **A blank course number crashed the program.** It segfaulted (exit 139). The course number format is now checked, and the line is reported.
- **Closed input made the menu loop forever.** The menu now stops when input ends.
- **Windows line endings broke files with prerequisites.** The original reported "CSCI100^M" as a missing course. The parser now strips the carriage return and a byte-order mark.
- **Bad data loaded silently.** Self-prerequisites, duplicate numbers and cycles all loaded with "File loaded successfully". The validator now rejects them, and cycle detection is iterative, so a 50,000-course chain does not overflow the stack.
- **The merge sort comment said stable, but it was not.** Three equal keys came out Third, First, Second. Duplicate course numbers are now rejected, so equal keys cannot exist.

## Course Outcomes

- **Outcome 4 (techniques and tools): met.** Interface-based architecture, unit tests, a build system and sanitizer runs replace the ad hoc structure of the original.
- **Outcome 5 (security mindset): met for this artifact.** All input is validated explicitly before it is stored, and bad data is rejected with a message that says where the problem is. Parameterized queries and schema constraints come with the database enhancement.
- **Outcome 3 (algorithms and trade-offs): partly.** I replaced the re-sort on every insert and measured the difference, and I picked a sorted vector knowing what it costs (see below). The main algorithm work is the next milestone.
- **Outcome 2 (communication): partly.** This narrative, the README with its architecture diagram, and error messages written for the person who has to fix the file. The code review video carries most of this outcome.

### Module One Plan Updates

- I named the whole-catalog operation replaceAll instead of importBatch, because it replaces the catalog and the old name did not say so.
- The sorted catalog is a plain sorted vector for now. The partition and tree structure goes behind the same interface in Milestone Three, and SqliteCourseRepository in Milestone Four, as planned.

I added a few things that were not in the plan: a byte-order-mark fix, bounded line reads, and a cap on how many errors are collected.

## Reflection

I learned that an all-or-nothing import does not need a database. It needs an order of operations where nothing is stored until everything has been checked, and a repository whose replaceAll only swaps in a batch that is already valid. When I add SQLite, the same service code will call a transaction instead, and the service will not have to change. I also saw how much the validator and parser split helps: one set of rules covers the file and the console, and the rules can be tested without touching a file.

### Challenges

A few things did not go the way I first wrote them:

- My first long-chain test failed because the test's number generator produced duplicate course numbers. The validator was right to reject the file, but it looked like a bug in the validator until I checked the numbers it was being given.
- I wrote a menu test expecting a blank name and an unknown prerequisite to both be reported. It failed, because the service stopped after the first kind of error. I decided the service was wrong, not the test, since making someone fix problems one round at a time is a poor experience, so add and edit now report both.
- Reporting missing prerequisites is trickier than it looks. If a line fails to parse, its course looks "missing" to every course that requires it. So reference checks only run after every line parses and passes its own checks. The trade-off is that a badly broken file can take two rounds of fixing.
- I measured the original's load time at four sizes instead of estimating it. The time roughly quadruples each time the catalog doubles (0.21 s at 1,000 courses, 12.3 s at 8,000), which is consistent with the O(n² log n) cost I described in the code review.

### Shortcomings

The catalog is in memory only, so nothing persists between runs. The sorted vector shifts elements on an interactive insert or remove, which is fine for a catalog but is O(n) per change. The code was built and tested with GCC on Linux; the original is a Visual Studio project, and I have not compiled the CMake build with Microsoft's compiler. I will incorporate my instructor's comments on this submission into the final ePortfolio version.
