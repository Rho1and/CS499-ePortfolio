#pragma once

#include <concepts>
#include <type_traits>
#include <vector>

#include "abcu/FibonacciHash.h"

namespace abcu {

/*
 * Concept: TreeNode
 * -----------------
 * What a class needs so RedBlackTree can use its objects as tree nodes. There is no node
 * class: the links live inside the object, and they are positions in the tree's vector.
 *
 *  - left, right, parent: the same unsigned integer type, holding positions in the vector
 *  - red: the red/black flag
 *  - operator<: the ordering of the tree. It must compare the sort data only, never the links.
 *  - movable
 */
template <typename T>
concept TreeNode = std::movable<T> && requires(T node, const T& other) {
    requires std::unsigned_integral<decltype(T::left)>;
    requires std::same_as<decltype(T::right), decltype(T::left)>;
    requires std::same_as<decltype(T::parent), decltype(T::left)>;
    { node.left } -> std::same_as<decltype(T::left)&>;
    { node.right } -> std::same_as<decltype(T::left)&>;
    { node.parent } -> std::same_as<decltype(T::left)&>;
    { node.red } -> std::same_as<bool&>;
    { other < other } -> std::convertible_to<bool>;
};

/*
 * Concept: PartitionSortable
 * --------------------------
 * What a class needs so PartitionSort can sort its objects. It is a TreeNode plus:
 *
 *  - PartitionType: the type of a partition (an integer, float, double, string or
 *    std::array<char, N>)
 *  - partitionList: ONE vector shared by the whole class, holding every partition in the
 *    order the sorted output should visit them. It must agree with operator<: if one
 *    partition comes before another in the list, every object in the first sorts before
 *    every object in the second.
 *  - partition: the partition of this object
 *  - extractPartition(): sets partition from the sort data. The class calls it when an
 *    object is created and whenever the sort data or the partition list changes. The
 *    sort never calls it, so the rules for choosing a partition live entirely in this
 *    function.
 *
 * PartitionSort puts each object in the tree of its stored partition and fills the trees
 * with operator<, so the primary sort variable and any fallback variables are decided by
 * the class's own operator<.
 */
template <typename T>
concept PartitionSortable = TreeNode<T> && requires(T item) {
    typename T::PartitionType;
    requires Hashable<typename T::PartitionType>;
    { T::partitionList } -> std::convertible_to<const std::vector<typename T::PartitionType>&>;
    { item.partition } -> std::same_as<typename T::PartitionType&>;
    item.extractPartition();
};

}  // namespace abcu
