---
title: "Original Code"
---

{% include nav.html %}

# Original Code

This is the ABCU course advising program as I submitted it in CS 300, before any enhancements. It is one file, Main.cpp, 426 lines long.

[View the file in the repository]({{ site.github.repository_url }}/blob/main/Original/CSS499_Capstone/Main.cpp)

{% raw %}
```cpp
#include <fstream>
#include <iostream>
#include <iomanip>
#include <set>
#include <string>
#include <sstream>
#include <vector>

using namespace std;

/*
 * Class: Course
 * -------------
 * Represents a university course with a course number, name, and optional list of prerequisites.
 */
class Course {
private:
	  string courseNumber;
	  string courseName;
	  vector<string> prerequisites;

public:
	  Course();
	  Course(string coursenumber, string coursename, vector<string> prereqs);
	  ~Course();

	  // Getters
	  string getCourseNumber();
	  string getCourseName();
	  vector<string> getPrerequisites();

	  // Output formatting
	  string toString();

	  // Comparison operators based on course number
	  bool operator<(const Course& other) const;
	  bool operator==(const Course& other) const;

};
```

```cpp
// Default constructor
Course::Course() : courseNumber(""), courseName("") {
	  this->prerequisites = vector<string>();
}

// Parameterized constructor
Course::Course(string coursenumber, string coursename, vector<string> prereqs = vector<string>()) :
	  courseNumber(coursenumber), courseName(coursename), prerequisites(prereqs) {

}

// Destructor
Course::~Course() {

}
```

```cpp
// // Accessors
string Course::getCourseNumber() {
	  return this->courseNumber;
}

string Course::getCourseName() {
	  return this->courseName;
}

vector<string> Course::getPrerequisites() {
	  return this->prerequisites;
}
```

```cpp
// Returns formatted string representation of the course
string Course::toString() {
	  string str = this->courseNumber + ", " + this->courseName;
	  if (this->prerequisites.size() > 0) {
			str += "\nPrerequisites: ";
			for (int i = 0; i < this->prerequisites.size(); i++) {
				  str += this->prerequisites.at(i) + ", ";
			}
			str = str.substr(0, str.length() - 2);
	  }
	  str += "\n";
	  return str;
}

// Comparison operators
bool Course::operator<(const Course& other) const {
	  return this->courseNumber < other.courseNumber;
}

bool Course::operator==(const Course& other) const {
	  return this->courseNumber == other.courseNumber;
}
```

```cpp
/*
 * Class: CourseList
 * -----------------
 * Manages a collection of Course objects, sorted by course number.
 */
class CourseList {
private:
	  vector<Course> courseList;

	  // Merge sort helper functions
	  void Merge(vector<Course>* copy, int begin, int mid, int end);
	  void MergeSort(vector<Course>* copy, int begin, int end);

	  // Binary search helper
	  int BinarySearch(const string& courseNumber, int begin, int end);

public:
	  CourseList();
	  ~CourseList();

	  void Sort();								// Sorts the course list
	  void Insert(Course course);					// Adds a new course to the list
	  Course Find(const string& courseNumber);	// Finds a course by number
	  bool Remove(const string& courseNumber);	// Removes a course by number
	  void Print();								// Prints all courses
};
```

```cpp
// Default constructor
CourseList::CourseList() {
	  this->courseList = vector<Course>();
}

// Destructor
CourseList::~CourseList() {

}
```

```cpp
// Performs merge sort on the internal course list
void CourseList::Sort() {
	  vector<Course> copy = this->courseList;
	  MergeSort(&copy, 0, this->courseList.size());
}

// Adds a course to the list and sorts
void CourseList::Insert(Course course) {
	  this->courseList.push_back(course);
	  Sort();
}

// Returns a Course object matching the given number, or an empty one if not found
Course CourseList::Find(const string& courseNumber) {
	  int index = BinarySearch(courseNumber, 0, this->courseList.size());
	  return index >= 0 ? this->courseList.at(index) : Course();
}
```

```cpp
// Removes a course by number if it exists
bool CourseList::Remove(const string& courseNumber) {
	  int index = BinarySearch(courseNumber, 0, this->courseList.size());
	  if (index < 0)
			return false;

	  // Shift elements left
	  for (int i = index; i < this->courseList.size() - 1; i++) {
			this->courseList.at(i) = this->courseList.at(i + 1);
	  }

	  this->courseList.resize(this->courseList.size() - 1);
	  return true;
}

// Prints all course data
void CourseList::Print() {
	  if (this->courseList.size() == 0) {
			cout << "No course data available." << endl << endl;
			return;
	  }

	  for (int i = 0; i < this->courseList.size(); i++) {
			cout << this->courseList.at(i).toString() << endl;
	  }
}
```

```cpp
/*
 * Function: Merge
 * ---------------
 * Merges two sorted subranges of the course list into a single sorted range.
 * Uses the provided auxiliary copy vector to temporarily hold the merged result.
 * This function assumes the ranges [begin, mid) and [mid, end) are already sorted.
 * The merged result is copied back into the main course list in sorted order.
 *
 * Parameters:
 *  - copy: pointer to a vector<Course> used as an auxiliary buffer
 *  - begin: starting index (inclusive) of the left subrange
 *  - mid: midpoint index (exclusive end of left, inclusive start of right)
 *  - end: ending index (exclusive) of the right subrange
 */
void CourseList::Merge(vector<Course>* copy, int begin, int mid, int end) {

	  int iteratorL = begin;
	  int iteratorR = mid;
	  int index = begin;

	  // while both lists contain elements, add the smallest element to the sorted list
	  while (iteratorL < mid && iteratorR < end) {
			copy->at(index++) = this->courseList.at(iteratorL) < this->courseList.at(iteratorR) ? this->courseList.at(iteratorL++) : this->courseList.at(iteratorR++);
	  }

	  // while the right list is empty, add elements from the left list to the sorted list
	  while (iteratorL < mid) {
			copy->at(index++) = this->courseList.at(iteratorL++);
	  }

	  // While the left list is empty, add elements from the right list to the sorted list
	  while (iteratorR < end) {
			copy->at(index++) = this->courseList.at(iteratorR++);
	  }

	  // copy the sorted list back to the original list
	  for (int i = begin; i < end; i++) {
			this->courseList.at(i) = copy->at(i);
	  }
}
```

```cpp
/*
 * Method: MergeSort
 * -------------------
 * Performs an in-place merge sort on the course list using a single auxiliary copy
 * vector passed by pointer. This reduces the space complexity to O(n) by avoiding
 * repeated allocations during recursive calls. The sorting is stable and based on
 * course number comparisons.
 *
 * Parameters:
 *  - copy: pointer to a vector<Course> used as a persistent auxiliary array
 *  - begin: starting index (inclusive) of the range to sort
 *  - end: ending index (exclusive) of the range to sort
 */
void CourseList::MergeSort(vector<Course>* copy, int begin, int end) {
	  // base case: vector size is 1 or less
	  if (end - begin <= 1) {
			return;
	  }

	  int mid = begin + (end - begin) / 2;

	  // recurse on the left and right halves
	  MergeSort(copy, begin, mid);
	  MergeSort(copy, mid, end);
	  // merge the sorted lists into a sorted list
	  Merge(copy, begin, mid, end);
}
```

```cpp
/*
 * Function: BinarySearch
 * ----------------------
 * Recursively performs a binary search on the sorted course list to locate
 * a course by its course number. Returns the index of the matching course
 * if found, or -1 if the course is not present. The search assumes that the
 * course list is already sorted in ascending order.
 *
 * Parameters:
 *  - courseNumber: the course number to search for
 *  - begin: starting index (inclusive) of the search range
 *  - end: ending index (exclusive) of the search range
 *
 * Returns:
 *  - Index of the course if found, or -1 if not found
 */
int CourseList::BinarySearch(const string& courseNumber, int begin, int end) {
	  if (end <= begin)
			return -1;

	  int mid = (begin + end) / 2;
	  string course = this->courseList.at(mid).getCourseNumber();

	  if (course == courseNumber)
			return mid;
	  else
			return courseNumber < course ? BinarySearch(courseNumber, begin, mid) : BinarySearch(courseNumber, mid + 1, end);
}
```

```cpp
/*
 * Function: loadData
 * ------------------
 * Loads and validates course data from a CSV file. Performs two passes:
 * 1. Validates format and verifies all prerequisites exist.
 * 2. Constructs and inserts Course objects into the CourseList.
 */
bool loadData(CourseList* list, string filename) {
	  ifstream file(filename);
	  if (!file.is_open()) {
			cout << "Error opening file. Please check the filename." << endl << endl;
			return false;
	  }

	  set<string> courses;
	  set<string> prerequisites;
	  string line;

	  // First pass: validate structure and collect all course codes
	  while (getline(file, line)) {
			istringstream strstream(line);
			vector<string> tokens;
			string token;

			while (getline(strstream, token, ',')) {
				  tokens.push_back(token);
			}

			if (tokens.size() < 2) {
				  cout << "Format error: each line must contain at least a course number and course name." << endl << endl;
				  return false;
			}

			string courseCode = tokens[0];
			courses.insert(courseCode);

			if (prerequisites.find(courseCode) != prerequisites.end()) {
				  prerequisites.erase(courseCode);
			}

			for (size_t i = 2; i < tokens.size(); i++) {
				  if (tokens[i] != "" && courses.find(tokens[i]) == courses.end()) {
						prerequisites.insert(tokens[i]);
				  }
			}
	  }

	  if (!prerequisites.empty()) {
			cout << "Missing prerequisite courses:" << endl;
			for (const auto& prereq : prerequisites) {
				  cout << prereq << endl;
			}
			cout << endl;
			return false;
	  }

	  // Second pass: build course list
	  file.clear();
	  file.seekg(0, ios::beg);
	  list->Remove("");	// Clear current list if needed (optional manual clear)

	  while (getline(file, line)) {
			istringstream ss(line);
			vector<string> tokens;
			string token;

			while (getline(ss, token, ',')) {
				  if (token != "")				// Do not push blank tokens into the list
						tokens.push_back(token);
			}

			string courseNumber = tokens[0];
			string courseName = tokens[1];
			vector<string> prereqs;

			for (size_t i = 2; i < tokens.size(); ++i) {
				  prereqs.push_back(tokens[i]);
			}

			Course course(courseNumber, courseName, prereqs);
			list->Insert(course);
	  }

	  file.close();
	  cout << "File loaded successfully." << endl << endl;
	  return true;
}
```

```cpp
/*
 * Function: main
 * --------------
 * Entry point for the ABCU Course Information Program.
 * Displays a menu allowing the user to load data, print course list, view a course, or exit.
 */
int main() {
	  CourseList courseList = CourseList();		// Main container for course data
	  string filename = "CS 300 ABCU_Advising_Program_Input.csv";		// Default data file
	  string courseNumber = "";
	  string line;
	  bool run = true;
	  char input;
	  Course course;


	  cout << "Welcome to the ABCU Course Information Program" << endl << endl;

	  // Main menu loop
	  while (run) {
			cout << "1. Load Data" << endl;
			cout << "2. Print Course List" << endl;
			cout << "3. Print Course Information" << endl;
			cout << "9. Exit" << endl;
			cout << "Enter Option: ";

			getline(cin, line);			// Read entire input line to avoid leftover characters
			input = line[0];			// Use only the first character for option selection
			cout << endl;


			switch (input - '0') {		// Convert char to int for menu selection
			case 1:
				  loadData(&courseList, filename);	// Load course data from file
				  break;

			case 2:
				  courseList.Print();					// Display all courses
				  break;

			case 3:
				  cout << "Please enter the course number. ";
				  getline(cin, courseNumber);			// Get course number from user
				  cout << endl;
				  course = courseList.Find(courseNumber);		// Search for course
				  if (course == Course()) {
						cout << courseNumber << " not found." << endl << endl;
				  }
				  else {
						cout << course.toString() << endl;		// Display course details
				  }
				  break;

			case 9:
				  run = false;								// Exit loop
				  break;

			default:
				  cout << "Invalid Selection.  Please enter 1, 2, 3, or 9." << endl << endl;
			}

			cout << endl;
	  }

	  cout << "Good bye" << endl;
}
```
{% endraw %}
