#include "abcu/Course.h"

#include <utility>

namespace abcu {

// Parameterized constructor
Course::Course(std::string number, std::string name, std::vector<std::string> prerequisites)
    : number_(std::move(number)),
      name_(std::move(name)),
      prerequisites_(std::move(prerequisites)) {}

// Returns formatted string representation of the course
std::string Course::toString() const {
    std::string text = number_ + ", " + name_;
    if (!prerequisites_.empty()) {
        text += "\nPrerequisites: ";
        for (std::size_t i = 0; i < prerequisites_.size(); ++i) {
            if (i > 0) text += ", ";
            text += prerequisites_[i];
        }
    }
    text += "\n";
    return text;
}

// Returns true if the number is four capital letters followed by three digits
bool isValidCourseNumber(const std::string& number) {
    if (number.size() != 7) return false;

    // first four characters must be capital letters
    for (std::size_t i = 0; i < 4; ++i) {
        if (number[i] < 'A' || number[i] > 'Z') return false;
    }

    // last three characters must be digits
    for (std::size_t i = 4; i < 7; ++i) {
        if (number[i] < '0' || number[i] > '9') return false;
    }
    return true;
}

}  // namespace abcu
