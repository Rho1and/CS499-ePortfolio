#include <iostream>

#include "test_framework.h"

int main() {
    for (const testfw::Case& c : testfw::registry()) {
        const int before = testfw::failureCount();
        c.body();
        std::cout << (testfw::failureCount() == before ? "[ pass ] " : "[ FAIL ] ") << c.name << "\n";
    }
    std::cout << "\n" << testfw::registry().size() << " tests, " << testfw::checkCount() << " checks, "
              << testfw::failureCount() << " failed\n";
    return testfw::failureCount() == 0 ? 0 : 1;
}
