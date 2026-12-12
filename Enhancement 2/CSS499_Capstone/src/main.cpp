#include <iostream>

#include "abcu/CatalogService.h"
#include "abcu/InMemoryCourseRepository.h"
#include "abcu/Menu.h"

/*
 * Function: main
 * --------------
 * Entry point for the ABCU Course Information Program.
 * Creates the repository, the service, and the menu, then runs the menu.
 * This is the only place that chooses how courses are stored.
 *
 * Usage: abcu_advisor [path to the CSV file]
 */
int main(int argc, char* argv[]) {
    const std::string csvPath = argc > 1 ? argv[1] : "data/sample_courses.csv";  // Default data file

    abcu::InMemoryCourseRepository repo;  // Stores the courses
    abcu::CatalogService service(repo);   // Applies the rules
    abcu::Menu menu(service, std::cin, std::cout, csvPath);
    menu.run();
    return 0;
}
