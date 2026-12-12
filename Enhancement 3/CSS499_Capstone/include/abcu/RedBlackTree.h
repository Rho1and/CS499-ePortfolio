#pragma once

#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "abcu/PartitionSortable.h"

namespace abcu {

/*
 * Class: RedBlackTree<T>
 * ----------------------
 * A self-balancing binary search tree whose objects are stored in one vector. The tree
 * logic runs on positions in that vector: each object holds the positions of its left
 * child, right child and parent, plus a red/black flag (see the TreeNode concept), so
 * there is no node class and no allocation per object. The position of the root is kept
 * next to the vector. A link that points nowhere holds the largest value of its type.
 *
 * The red-black rules keep the tree balanced:
 *  1. the root is black
 *  2. a red object never has a red parent
 *  3. every path from the root down to an empty link has the same number of black objects
 * so the height is at most 2 * log2(n + 1). Insertion restores the rules with recoloring
 * and at most two rotations. A rotation only rewrites links; no object moves.
 *
 *  - insert: O(log n)
 *  - inOrder: O(n)
 *
 * Objects equal under operator< go to the right of the ones already stored, so equal
 * objects come out in the order they were inserted. There is no erase and no lookup,
 * because the trees only exist while PartitionSort runs.
 */
template <TreeNode T>
class RedBlackTree {
public:
    using Index = std::remove_cv_t<decltype(T::left)>;
    static constexpr Index kNull = std::numeric_limits<Index>::max();

    void reserve(std::size_t count) { items_.reserve(count); }

    /*
     * Method: insert
     * --------------
     * Adds an object at the end of the vector, links it into the tree where operator< puts
     * it, and restores the red-black rules. Throws std::length_error if the position type
     * has no room for another object.
     *
     * Parameters:
     *  - item: the object to add
     */
    void insert(T item) {
        if (items_.size() >= kNull) throw std::length_error("RedBlackTree is full");
        const Index node = static_cast<Index>(items_.size());
        items_.push_back(std::move(item));
        items_[node].left = kNull;
        items_[node].right = kNull;

        // walk down from the root: left when smaller, right otherwise
        Index parent = kNull;
        Index current = root_;
        bool wentLeft = false;
        while (current != kNull) {
            parent = current;
            wentLeft = items_[node] < items_[current];
            current = wentLeft ? items_[current].left : items_[current].right;
        }

        items_[node].parent = parent;
        if (parent == kNull) {
            root_ = node;
        } else if (wentLeft) {
            items_[parent].left = node;
        } else {
            items_[parent].right = node;
        }
        items_[node].red = true;
        fixAfterInsert(node);
    }

    // Calls visit(item) for every object in sorted order; the objects may be changed or moved out
    template <typename Visit>
    void inOrder(Visit&& visit) {
        for (Index node = leftmost(root_); node != kNull; node = next(node)) visit(items_[node]);
    }
    template <typename Visit>
    void inOrder(Visit&& visit) const {
        for (Index node = leftmost(root_); node != kNull; node = next(node)) visit(items_[node]);
    }

    std::size_t size() const noexcept { return items_.size(); }
    bool empty() const noexcept { return items_.empty(); }
    Index root() const noexcept { return root_; }

    // Removes every object but keeps the vector's memory, so the tree can be filled again
    void clear() {
        items_.clear();
        root_ = kNull;
    }

    // Length of the longest path from the root down, counted in objects (used by the tests)
    std::size_t height() const { return heightOf(root_); }

    /*
     * Method: validate
     * ----------------
     * Checks every rule of the tree (used by the tests): the links agree with each other,
     * the order is correct, the three red-black rules hold, and every object is reachable.
     *
     * Parameters:
     *  - reason: if given, receives a description of what is wrong
     *
     * Returns:
     *  - true if the tree is valid
     */
    bool validate(std::string* reason = nullptr) const {
        auto fail = [reason](const char* message) {
            if (reason) *reason = message;
            return false;
        };
        if (items_.empty()) return root_ == kNull ? true : fail("an empty tree has a root");
        if (root_ >= items_.size()) return fail("the root is not a position in the vector");
        if (items_[root_].parent != kNull) return fail("the root has a parent");
        if (items_[root_].red) return fail("the root is red");

        std::size_t reached = 0;
        if (blackHeight(root_, reached, fail) < 0) return false;
        if (reached != items_.size()) return fail("some objects cannot be reached from the root");

        // in-order must never step backwards
        Index previous = kNull;
        for (Index node = leftmost(root_); node != kNull; node = next(node)) {
            if (previous != kNull && items_[node] < items_[previous]) return fail("objects are out of order");
            previous = node;
        }
        return true;
    }

private:
    static bool isRed(const std::vector<T>& items, Index node) { return node != kNull && items[node].red; }

    // Rewrites the links so that node's right child takes its place and node becomes that child's left child
    void rotateLeft(Index node) {
        const Index pivot = items_[node].right;
        items_[node].right = items_[pivot].left;
        if (items_[pivot].left != kNull) items_[items_[pivot].left].parent = node;
        replaceChild(node, pivot);
        items_[pivot].left = node;
        items_[node].parent = pivot;
    }

    // The mirror image of rotateLeft
    void rotateRight(Index node) {
        const Index pivot = items_[node].left;
        items_[node].left = items_[pivot].right;
        if (items_[pivot].right != kNull) items_[items_[pivot].right].parent = node;
        replaceChild(node, pivot);
        items_[pivot].right = node;
        items_[node].parent = pivot;
    }

    // Makes replacement take node's place under node's parent (or become the root)
    void replaceChild(Index node, Index replacement) {
        const Index parent = items_[node].parent;
        items_[replacement].parent = parent;
        if (parent == kNull) {
            root_ = replacement;
        } else if (items_[parent].left == node) {
            items_[parent].left = replacement;
        } else {
            items_[parent].right = replacement;
        }
    }

    // Restores rule 2 after a red object was added
    void fixAfterInsert(Index node) {
        while (isRed(items_, items_[node].parent)) {
            Index parent = items_[node].parent;
            const Index grandparent = items_[parent].parent;  // exists: a red parent is never the black root
            if (parent == items_[grandparent].left) {
                const Index uncle = items_[grandparent].right;
                if (isRed(items_, uncle)) {
                    // red uncle: push the blackness down from the grandparent and continue upward
                    items_[parent].red = false;
                    items_[uncle].red = false;
                    items_[grandparent].red = true;
                    node = grandparent;
                } else {
                    if (node == items_[parent].right) {  // bent path: straighten it first
                        node = parent;
                        rotateLeft(node);
                        parent = items_[node].parent;
                    }
                    items_[parent].red = false;
                    items_[grandparent].red = true;
                    rotateRight(grandparent);
                }
            } else {
                const Index uncle = items_[grandparent].left;
                if (isRed(items_, uncle)) {
                    items_[parent].red = false;
                    items_[uncle].red = false;
                    items_[grandparent].red = true;
                    node = grandparent;
                } else {
                    if (node == items_[parent].left) {
                        node = parent;
                        rotateRight(node);
                        parent = items_[node].parent;
                    }
                    items_[parent].red = false;
                    items_[grandparent].red = true;
                    rotateLeft(grandparent);
                }
            }
        }
        items_[root_].red = false;
    }

    // The smallest object in the subtree under node
    Index leftmost(Index node) const {
        if (node == kNull) return kNull;
        while (items_[node].left != kNull) node = items_[node].left;
        return node;
    }

    // The object after node in sorted order, found with the links only (no stack, no recursion)
    Index next(Index node) const {
        if (items_[node].right != kNull) return leftmost(items_[node].right);
        Index parent = items_[node].parent;
        while (parent != kNull && node == items_[parent].right) {
            node = parent;
            parent = items_[parent].parent;
        }
        return parent;
    }

    std::size_t heightOf(Index node) const {
        if (node == kNull) return 0;
        const std::size_t left = heightOf(items_[node].left);
        const std::size_t right = heightOf(items_[node].right);
        return 1 + (left > right ? left : right);
    }

    // Returns the number of black objects on every path below node, or -1 after reporting a broken rule
    template <typename Fail>
    long blackHeight(Index node, std::size_t& reached, Fail& fail) const {
        if (node == kNull) return 1;
        ++reached;
        if (reached > items_.size()) {
            fail("the links form a cycle");
            return -1;
        }
        const T& item = items_[node];
        for (const Index child : {item.left, item.right}) {
            if (child == kNull) continue;
            if (child >= items_.size()) {
                fail("a link is not a position in the vector");
                return -1;
            }
            if (items_[child].parent != node) {
                fail("a child does not point back at its parent");
                return -1;
            }
            if (item.red && items_[child].red) {
                fail("a red object has a red child");
                return -1;
            }
        }
        const long left = blackHeight(item.left, reached, fail);
        if (left < 0) return -1;
        const long right = blackHeight(item.right, reached, fail);
        if (right < 0) return -1;
        if (left != right) {
            fail("two paths have different numbers of black objects");
            return -1;
        }
        return left + (item.red ? 0 : 1);
    }

    std::vector<T> items_;
    Index root_ = kNull;
};

}  // namespace abcu
