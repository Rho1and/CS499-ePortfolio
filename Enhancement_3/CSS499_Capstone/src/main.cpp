#include <exception>
#include <iostream>

#include "abcu/CatalogService.h"
#include "abcu/Menu.h"
#include "abcu/SqliteCourseRepository.h"

/*
 * Function: main
 * --------------
 * Entry point for the ABCU Course Information Program.
 * Creates the repository, the service, and the menu, then runs the menu.
 * This is the only place that chooses how courses are stored. They are kept in a SQLite
 * database, so the catalog is still there the next time the program runs.
 *
 * Usage: abcu_advisor [path to the CSV file] [path to the database file]
 *        use ":memory:" as the database path to keep nothing between runs
 */
int main(int argc, char* argv[]) {
    const std::string csvPath = argc > 1 ? argv[1] : "data/sample_courses.csv";  // Default data file
    const std::string dbPath = argc > 2 ? argv[2] : "abcu_courses.db";           // Default database file

    try {
        abcu::SqliteCourseRepository repo(dbPath);  // Stores the courses
        abcu::CatalogService service(repo);         // Applies the rules
        abcu::Menu menu(service, std::cin, std::cout, csvPath);
        menu.run();
    } catch (const std::exception& error) {
        std::cerr << "The program cannot continue: " << error.what() << "\n";
        return 1;
    }
    return 0;
}
