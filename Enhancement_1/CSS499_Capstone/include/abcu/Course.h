#pragma once

#include <string>
#include <vector>

namespace abcu {

/*
 * Class: Course
 * -------------
 * Represents a university course with a course number, name, and optional list of prerequisites.
 * A course is identified by its course number, so the comparison operators only look at the number.
 * The class does not validate its data; Validator checks it so the same rules apply everywhere.
 */
class Course {
public:
    Course(std::string number, std::string name, std::vector<std::string> prerequisites = {});

    // Getters
    const std::string& getCourseNumber() const noexcept { return number_; }
    const std::string& getCourseName() const noexcept { return name_; }
    const std::vector<std::string>& getPrerequisites() const noexcept { return prerequisites_; }

    // Output formatting
    std::string toString() const;

    // Comparison operators based on course number
    bool operator<(const Course& other) const { return number_ < other.number_; }
    bool operator==(const Course& other) const { return number_ == other.number_; }

private:
    std::string number_;
    std::string name_;
    std::vector<std::string> prerequisites_;
};

// Returns true if the number is four capital letters followed by three digits, such as CSCI200
bool isValidCourseNumber(const std::string& number);

}  // namespace abcu
