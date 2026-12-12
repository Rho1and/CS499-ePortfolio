#pragma once

#include <string>
#include <unordered_map>

#include "abcu/CourseRepository.h"
#include "abcu/PartitionSort.h"

namespace abcu {

/*
 * Class: InMemoryCourseRepository
 * -------------------------------
 * Keeps the courses in a hash table keyed by course number and sorts them with
 * PartitionSort only when a sorted list is asked for. Costs:
 *
 *  - insert, update, remove, find: O(1) on average
 *  - listAll: PartitionSort, which approaches O(n + k) when the course numbers spread well
 *    over the k = 676 partitions of Course::partitionList
 *  - prerequisiteChain: one visit per course in the chain, O(chain size) on average
 *  - replaceAll: O(n), with no sorting at all
 *
 * A course whose partition is not in Course::partitionList (a number that does not start
 * with two capital letters) is rejected by insert and replaceAll, so every stored course
 * can be sorted. CatalogService validates the format first, so the program never hits this.
 */
class InMemoryCourseRepository : public CourseRepository {
public:
    bool insert(const Course& course) override;
    bool update(const Course& course) override;
    bool remove(const std::string& courseNumber) override;
    std::optional<Course> find(const std::string& courseNumber) const override;
    std::vector<Course> listAll() const override;
    std::vector<std::string> findDependents(const std::string& courseNumber) const override;
    std::optional<std::vector<std::string>> prerequisiteChain(const std::string& courseNumber) const override;
    bool replaceAll(const std::vector<Course>& courses) override;
    std::size_t size() const override { return courses_.size(); }

private:
    std::unordered_map<std::string, Course> courses_;
    mutable PartitionSort<Course> sorter_;  // its trees are emptied after every sort
};

}  // namespace abcu
