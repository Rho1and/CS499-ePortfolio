#pragma once

#include <stdexcept>
#include <utility>
#include <vector>

#include "abcu/HashMap.h"
#include "abcu/PartitionSortable.h"
#include "abcu/RedBlackTree.h"

namespace abcu {

/*
 * Class: PartitionSort<T>
 * -----------------------
 * A sorting algorithm that does its work up front. The class being sorted supplies a
 * partition list (see PartitionSortable.h) and every object carries its own partition.
 * Setup builds a hash map with one empty red-black tree per partition. Sorting then:
 *
 *  1. looks up the tree for each object's partition, with one hash and no comparisons,
 *     and inserts the object there, ordered by the class's own operator<
 *  2. walks the partition list in order and reads each tree in order, which produces
 *     the whole set in sorted order with no merge step
 *
 * The trees and the map only exist to sort. After the sorted vector is returned they are
 * emptied, and they keep their memory so the same PartitionSort can sort again.
 *
 * Cost, with n objects, k partitions and n_j objects in partition j:
 *  - setup (build): O(k), once
 *  - step 1: O(n) hashing plus O(sum of n_j log n_j) inside the trees
 *  - step 2: O(n + k)
 * When the objects spread well over the partitions every tree is small, and the cost
 * approaches O(n + k). If they all land in one partition it is one balanced tree, O(n log n).
 * Correctness never depends on how the objects spread; only speed does.
 *
 * The caller's responsibilities, which cannot be checked here:
 *  - the partition list must be in the order of operator<
 *  - after the list or the extraction rules change, call extractPartition on every object
 *    and call build() again
 *
 * Errors (std::invalid_argument):
 *  - build: the partition list has the same partition twice
 *  - sort: an object's partition is not in the list. The objects passed in are lost, and
 *    the PartitionSort is ready to be used again.
 * Error (std::logic_error):
 *  - sort: the partition list changed after build(), so some objects could not be read out
 */
template <PartitionSortable T>
class PartitionSort {
public:
    using Partition = typename T::PartitionType;

    PartitionSort() { build(); }

    /*
     * Method: build
     * -------------
     * Creates the map with one empty tree for each entry of T::partitionList. Call it again
     * after the partition list changes. Throws std::invalid_argument if the list holds the
     * same partition twice.
     */
    void build() {
        trees_ = HashMap<Partition, RedBlackTree<T>>();
        trees_.reserve(T::partitionList.size());
        for (const Partition& partition : T::partitionList) {
            if (!trees_.insert(partition, RedBlackTree<T>()).second) {
                throw std::invalid_argument("the partition list contains the same partition twice");
            }
        }
    }

    // True if the partition is one the sort can place objects in
    bool hasPartition(const Partition& partition) const { return trees_.find(partition) != nullptr; }

    std::size_t partitionCount() const noexcept { return trees_.size(); }

    /*
     * Method: sort
     * ------------
     * Puts each object in the tree for its partition, then reads the trees in partition
     * list order. The objects are moved, so pass a copy to keep the original vector. Every
     * object's partition must already be set. The trees are emptied afterward.
     *
     * Parameters:
     *  - items: the objects to sort
     *
     * Returns:
     *  - the objects in sorted order
     */
    std::vector<T> sort(std::vector<T> items) {
        std::vector<T> sorted;
        if (items.empty()) return sorted;
        const std::size_t total = items.size();
        try {
            for (T& item : items) {
                RedBlackTree<T>* tree = trees_.find(item.partition);
                if (!tree) throw std::invalid_argument("an object's partition is not in the partition list");
                tree->insert(std::move(item));
            }
            std::vector<T>().swap(items);  // release the moved-from shells before the output is allocated

            sorted.reserve(total);
            for (const Partition& partition : T::partitionList) {
                RedBlackTree<T>* tree = trees_.find(partition);
                if (!tree) throw std::logic_error("the partition list changed since build(); call build() again");
                tree->inOrder([&sorted](T& item) { sorted.push_back(std::move(item)); });
                tree->clear();
            }
            // an object in a tree that is no longer in the list was never read out
            if (sorted.size() != total) throw std::logic_error("the partition list changed since build(); call build() again");
        } catch (...) {
            clearTrees();
            throw;
        }
        return sorted;
    }

private:
    // Empties every tree, including any the partition list no longer names
    void clearTrees() {
        trees_.forEach([](const Partition&, RedBlackTree<T>& tree) { tree.clear(); });
    }

    HashMap<Partition, RedBlackTree<T>> trees_;
};

}  // namespace abcu
