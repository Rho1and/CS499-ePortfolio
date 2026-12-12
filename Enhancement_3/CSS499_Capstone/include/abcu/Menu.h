#pragma once

#include <istream>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

#include "abcu/CatalogService.h"

namespace abcu {

// Longest line accepted from the console
constexpr std::size_t kMaxConsoleLine = 256;

/*
 * Class: Menu
 * -----------
 * Console menu for the ABCU Course Information Program. It reads lines, calls
 * CatalogService, and prints the results. It has no rules of its own about courses.
 * The input and output streams are passed in so tests can run a scripted session.
 *
 * Console input is not trusted: lines have a length limit, the program ends if input
 * is closed, and control characters are replaced before anything typed is printed back.
 */
class Menu {
public:
    Menu(CatalogService& service, std::istream& in, std::ostream& out, std::string csvPath);

    void run();  // Shows the menu until the user exits or input is closed

private:
    void printMenu();
    void handleLoad();                // Option 1: load the CSV file (asks first if the catalog already has courses)
    void handlePrintList();           // Option 2: print all courses
    void handleCourseInfo();          // Option 3: print one course
    void handleAdd();                 // Option 4: add a course
    void handleEdit();                // Option 5: edit a course
    void handleRemove();              // Option 6: remove a course
    void handlePrerequisiteChain();   // Option 7: print every prerequisite of a course

    // Prints the prompt and reads a line; returns nothing if input was closed or the line was too long
    std::optional<std::string> ask(const std::string& prompt);

    // Same as ask, but the reply is trimmed and converted to capital letters
    std::optional<std::string> askCourseNumber(const std::string& prompt);

    // Prints each error on its own line
    void printErrors(const std::vector<std::string>& errors);

    CatalogService& service_;
    std::istream& in_;
    std::ostream& out_;
    std::string csvPath_;
    bool inputClosed_ = false;
};

}  // namespace abcu
