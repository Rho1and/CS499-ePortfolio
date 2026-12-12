#include "abcu/Course.h"

#include <utility>

namespace abcu {

// Every pair of capital letters from AA to ZZ, in sorted order
static std::vector<std::string> makeTwoLetterPartitions() {
    std::vector<std::string> list;
    list.reserve(26 * 26);
    for (char first = 'A'; first <= 'Z'; ++first) {
        for (char second = 'A'; second <= 'Z'; ++second) list.push_back(std::string{first, second});
    }
    return list;
}

std::vector<std::string> Course::partitionList = makeTwoLetterPartitions();

// Parameterized constructor
Course::Course(std::string number, std::string name, std::vector<std::string> prerequisites)
    : number_(std::move(number)),
      name_(std::move(name)),
      prerequisites_(std::move(prerequisites)) {
    extractPartition();
}

// The rule for choosing a partition: the first two characters of the course number.
// A number that is not in the format gets a partition that is not in the list, which the sort rejects.
void Course::extractPartition() {
    partition = number_.substr(0, 2);
}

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
