#include "abcu/Menu.h"

#include "abcu/Text.h"
#include "abcu/Validator.h"

namespace abcu {

namespace {

// Splits a comma-separated list of course numbers, trims each one and converts it to capital letters;
// for example "csci200, math101 ,," gives CSCI200 and MATH101
std::vector<std::string> parsePrerequisiteList(const std::string& input) {
    std::vector<std::string> result;
    for (const std::string& field : text::splitFields(input)) {
        const std::string cleaned = text::toUpper(text::trim(field));
        if (!cleaned.empty()) result.push_back(cleaned);
    }
    return result;
}

}  // namespace

Menu::Menu(CatalogService& service, std::istream& in, std::ostream& out, std::string csvPath)
    : service_(service), in_(in), out_(out), csvPath_(std::move(csvPath)) {}

/*
 * Method: run
 * -----------
 * Entry point for the ABCU Course Information Program menu. Shows the options and runs
 * the one the user picks until the user exits or input is closed.
 */
void Menu::run() {
    out_ << "Welcome to the ABCU Course Information Program\n\n";

    while (!inputClosed_) {
        printMenu();
        const std::optional<std::string> reply = ask("Enter Option: ");
        if (!reply) {
            if (inputClosed_) break;
            out_ << "\nThat entry was too long.\n\n";
            continue;
        }
        out_ << "\n";

        // the whole line must be one menu character, so "1abc" is not option 1
        const std::string choice = text::trim(*reply);
        const char option = choice.size() == 1 ? choice[0] : '\0';

        switch (option) {
            case '1': handleLoad(); break;
            case '2': handlePrintList(); break;
            case '3': handleCourseInfo(); break;
            case '4': handleAdd(); break;
            case '5': handleEdit(); break;
            case '6': handleRemove(); break;
            case '7': handlePrerequisiteChain(); break;
            case '9': out_ << "Good bye\n"; return;
            default:
                out_ << "Invalid Selection.  Please enter 1-7 or 9.\n\n";
        }
        out_ << "\n";
    }
    out_ << "\nInput closed. Good bye\n";
}

// Prints the list of options
void Menu::printMenu() {
    out_ << "1. Load Data\n"
         << "2. Print Course List\n"
         << "3. Print Course Information\n"
         << "4. Add a Course\n"
         << "5. Edit a Course\n"
         << "6. Remove a Course\n"
         << "7. Print Prerequisite Chain\n"
         << "9. Exit\n";
}

// Prints the prompt and reads one line; returns nothing if input was closed or the line was too long
std::optional<std::string> Menu::ask(const std::string& prompt) {
    out_ << prompt << std::flush;
    std::string line;
    const text::LineStatus status = text::readBoundedLine(in_, line, kMaxConsoleLine);
    if (status == text::LineStatus::EndOfInput) {
        inputClosed_ = true;
        return std::nullopt;
    }
    if (status == text::LineStatus::TooLong) return std::nullopt;
    return line;
}

// Reads a course number; it is trimmed and converted to capital letters
std::optional<std::string> Menu::askCourseNumber(const std::string& prompt) {
    const std::optional<std::string> reply = ask(prompt);
    if (!reply) {
        if (!inputClosed_) out_ << "\nThat entry was too long. Cancelled.\n";
        return std::nullopt;
    }
    out_ << "\n";
    return text::toUpper(text::trim(*reply));
}

// Prints each error on its own line
void Menu::printErrors(const std::vector<std::string>& errors) {
    for (const std::string& error : errors) out_ << "  - " << error << "\n";
    out_ << "\n";
}

// Loads the course data from the CSV file; a catalog that already has courses is only replaced if the user confirms
void Menu::handleLoad() {
    const std::size_t existing = service_.courseCount();
    if (existing > 0) {
        const auto confirm = ask("Loading replaces the " + std::to_string(existing) + " courses in the catalog. Continue? (y/n): ");
        if (!confirm) return;
        out_ << "\n";
        if (text::toUpper(text::trim(*confirm)) != "Y") {
            out_ << "Cancelled.\n\n";
            return;
        }
    }
    const ImportResult result = service_.importCsv(csvPath_);
    if (result.ok) {
        out_ << "File loaded successfully. " << result.imported << " courses loaded.\n\n";
    } else {
        out_ << "The file was not loaded and the current catalog was not changed:\n";
        printErrors(result.errors);
    }
}

// Prints all courses in course number order
void Menu::handlePrintList() {
    const std::vector<Course> courses = service_.listCourses();
    if (courses.empty()) {
        out_ << "No course data available.\n\n";
        return;
    }
    for (const Course& course : courses) out_ << course.toString() << "\n";
}

// Asks for a course number and prints that course
void Menu::handleCourseInfo() {
    const auto number = askCourseNumber("Please enter the course number. ");
    if (!number) return;
    if (!isValidCourseNumber(*number)) {
        out_ << "'" << text::sanitizeForDisplay(*number)
             << "' is not a valid course number (four letters then three digits, such as CSCI200).\n\n";
        return;
    }
    const std::optional<Course> course = service_.findCourse(*number);
    if (!course) {
        out_ << *number << " not found.\n\n";
        return;
    }
    out_ << course->toString() << "\n";
}

// Asks for the number, name, and prerequisites of a new course and adds it
void Menu::handleAdd() {
    const auto number = askCourseNumber("Course number (for example CSCI200): ");
    if (!number) return;
    const auto name = ask("Course name: ");
    if (!name) return;
    const auto prereqs = ask("Prerequisites, comma-separated (blank for none): ");
    if (!prereqs) return;
    out_ << "\n";

    const OperationResult result =
        service_.addCourse(Course(*number, text::trim(*name), parsePrerequisiteList(*prereqs)));
    if (result.ok) {
        out_ << *number << " added.\n\n";
    } else {
        out_ << "The course was not added:\n";
        printErrors(result.errors);
    }
}

// Asks for a course number, then a new name and new prerequisites
void Menu::handleEdit() {
    const auto number = askCourseNumber("Course number to edit: ");
    if (!number) return;
    const std::optional<Course> existing = isValidCourseNumber(*number) ? service_.findCourse(*number) : std::nullopt;
    if (!existing) {
        out_ << text::sanitizeForDisplay(*number) << " not found.\n\n";
        return;
    }
    out_ << "Current record:\n" << existing->toString() << "\n";

    const auto name = ask("New name (blank to keep): ");
    if (!name) return;
    const auto prereqs = ask("New prerequisites, comma-separated (blank to keep, '-' for none): ");
    if (!prereqs) return;
    out_ << "\n";

    // a blank answer keeps the current value, and '-' clears the prerequisites
    const std::string newName = text::trim(*name).empty() ? existing->getCourseName() : text::trim(*name);
    const std::string prereqText = text::trim(*prereqs);
    std::vector<std::string> newPrereqs = existing->getPrerequisites();
    if (prereqText == "-") {
        newPrereqs.clear();
    } else if (!prereqText.empty()) {
        newPrereqs = parsePrerequisiteList(prereqText);
    }

    const OperationResult result = service_.editCourse(Course(*number, newName, newPrereqs));
    if (result.ok) {
        out_ << *number << " updated.\n\n";
    } else {
        out_ << "The course was not changed:\n";
        printErrors(result.errors);
    }
}

// Asks for a course number and removes that course after the user confirms
void Menu::handleRemove() {
    const auto number = askCourseNumber("Course number to remove: ");
    if (!number) return;
    if (!isValidCourseNumber(*number) || !service_.findCourse(*number)) {
        out_ << text::sanitizeForDisplay(*number) << " not found.\n\n";
        return;
    }
    const auto confirm = ask("Remove " + *number + "? (y/n): ");
    if (!confirm) return;
    out_ << "\n";
    if (text::toUpper(text::trim(*confirm)) != "Y") {
        out_ << "Cancelled.\n\n";
        return;
    }
    const OperationResult result = service_.removeCourse(*number);
    if (result.ok) {
        out_ << *number << " removed.\n\n";
    } else {
        out_ << "The course was not removed:\n";
        printErrors(result.errors);
    }
}

// Asks for a course number and prints every course that must be taken before it
void Menu::handlePrerequisiteChain() {
    const auto number = askCourseNumber("Course number: ");
    if (!number) return;
    const auto chain = isValidCourseNumber(*number) ? service_.prerequisiteChain(*number) : std::nullopt;
    if (!chain) {
        out_ << text::sanitizeForDisplay(*number) << " not found.\n\n";
        return;
    }
    if (chain->empty()) {
        out_ << *number << " has no prerequisites.\n\n";
        return;
    }
    out_ << "Everything required before " << *number << ":\n";
    for (const std::string& prereq : *chain) {
        const std::optional<Course> course = service_.findCourse(prereq);
        out_ << "  " << prereq;
        if (course) out_ << ", " << course->getCourseName();
        out_ << "\n";
    }
    out_ << "\n";
}

}  // namespace abcu
