#pragma once

// A deliberately tiny test harness (no external dependency, so the project
// builds anywhere CMake and a C++17 compiler do). TEST(name) registers a case;
// CHECK / CHECK_EQ record a failure and keep going, so one run reports every
// problem instead of stopping at the first.

#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace testfw {

struct Case {
    const char* name;
    std::function<void()> body;
};

inline std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

inline int& failureCount() {
    static int failures = 0;
    return failures;
}

inline int& checkCount() {
    static int checks = 0;
    return checks;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> body) { registry().push_back({name, std::move(body)}); }
};

template <typename A, typename B>
void checkEqual(const A& actual, const B& expected, const char* actualText, const char* file, int line) {
    ++checkCount();
    if (!(actual == expected)) {
        ++failureCount();
        std::ostringstream message;
        message << file << ":" << line << ": CHECK_EQ failed: " << actualText << "\n    actual:   " << actual
                << "\n    expected: " << expected << "\n";
        std::cerr << message.str();
    }
}

// A file in the system temp directory that is deleted when the object goes away.
class TempFile {
public:
    explicit TempFile(const std::string& contents) {
        static int counter = 0;
        path_ = (std::filesystem::temp_directory_path() / ("abcu_test_" + std::to_string(++counter) + ".csv")).string();
        std::ofstream out(path_, std::ios::binary);
        out << contents;
    }
    ~TempFile() { std::filesystem::remove(path_); }
    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
    const std::string& path() const { return path_; }

private:
    std::string path_;
};

}  // namespace testfw

#define TEST(name)                                          \
    static void name();                                     \
    static testfw::Registrar registrar_##name(#name, name); \
    static void name()

#define CHECK(condition)                                                                              \
    do {                                                                                              \
        ++testfw::checkCount();                                                                       \
        if (!(condition)) {                                                                           \
            ++testfw::failureCount();                                                                 \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " << #condition << "\n";    \
        }                                                                                             \
    } while (0)

#define CHECK_EQ(actual, expected) testfw::checkEqual((actual), (expected), #actual, __FILE__, __LINE__)
