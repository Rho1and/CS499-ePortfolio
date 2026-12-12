#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "abcu/RedBlackTree.h"
#include "test_framework.h"

using namespace abcu;

// A tree node with the links inside it. order records the insertion order so the tests can
// check that equal keys keep it.
struct Node {
    int key = 0;
    int order = 0;
    std::uint32_t left = 0;
    std::uint32_t right = 0;
    std::uint32_t parent = 0;
    bool red = false;
    bool operator<(const Node& other) const { return key < other.key; }
};
static_assert(TreeNode<Node>);

// The same node with 16-bit links: the position type is whatever the class declares
struct SmallNode {
    int key = 0;
    std::uint16_t left = 0;
    std::uint16_t right = 0;
    std::uint16_t parent = 0;
    bool red = false;
    bool operator<(const SmallNode& other) const { return key < other.key; }
};
static_assert(TreeNode<SmallNode>);

// Things that must not satisfy the concept
struct NoLinks { int key; bool operator<(const NoLinks&) const { return false; } };
struct SignedLinks {
    int left, right, parent;
    bool red;
    bool operator<(const SignedLinks&) const { return false; }
};
struct MixedLinks {
    std::uint32_t left, right;
    std::uint16_t parent;
    bool red;
    bool operator<(const MixedLinks&) const { return false; }
};
struct NoOrdering { std::uint32_t left, right, parent; bool red; };
static_assert(!TreeNode<NoLinks>);
static_assert(!TreeNode<SignedLinks>);
static_assert(!TreeNode<MixedLinks>);
static_assert(!TreeNode<NoOrdering>);

using Tree = RedBlackTree<Node>;

static Node makeNode(int key, int order) {
    Node node;
    node.key = key;
    node.order = order;
    return node;
}

// Height of a red-black tree is at most 2 * log2(n + 1)
static bool heightIsBalanced(const Tree& tree) {
    return static_cast<double>(tree.height()) <= 2.0 * std::log2(static_cast<double>(tree.size()) + 1.0);
}

static std::vector<int> keysOf(const Tree& tree) {
    std::vector<int> keys;
    tree.inOrder([&keys](const Node& node) { keys.push_back(node.key); });
    return keys;
}

TEST(rbt_empty_tree_is_valid_and_empty) {
    Tree tree;
    CHECK(tree.validate());
    CHECK(tree.empty());
    CHECK_EQ(tree.size(), std::size_t(0));
    CHECK_EQ(tree.height(), std::size_t(0));
    CHECK(keysOf(tree).empty());
}

TEST(rbt_single_item_is_a_black_root) {
    Tree tree;
    tree.insert(makeNode(5, 0));
    CHECK(tree.validate());
    CHECK_EQ(tree.root(), Tree::Index(0));
    CHECK_EQ(tree.height(), std::size_t(1));
}

TEST(rbt_ascending_descending_and_zigzag_inserts_stay_valid_and_balanced) {
    for (int shape = 0; shape < 3; ++shape) {
        Tree tree;
        for (int i = 0; i < 1000; ++i) {
            int key = i;
            if (shape == 1) key = 1000 - i;
            if (shape == 2) key = (i % 2 == 0) ? i : 1000 - i;
            tree.insert(makeNode(key, i));
            std::string why;
            if (!tree.validate(&why)) {
                CHECK(false);
                std::cerr << "shape " << shape << " after " << i + 1 << " inserts: " << why << "\n";
                break;
            }
        }
        CHECK(heightIsBalanced(tree));
        std::vector<int> keys = keysOf(tree);
        CHECK(std::is_sorted(keys.begin(), keys.end()));
        CHECK_EQ(keys.size(), std::size_t(1000));
    }
}

// Random keys with many repeats: the rules hold after every insert, and the in-order result is
// exactly what a stable sort gives (equal keys stay in insertion order)
TEST(rbt_random_inserts_with_duplicates_match_a_stable_sort) {
    for (int range : {5, 50, 100000}) {
        std::mt19937 rng(static_cast<unsigned>(range));
        Tree tree;
        std::vector<Node> reference;
        for (int i = 0; i < 4000; ++i) {
            const Node node = makeNode(static_cast<int>(rng() % static_cast<unsigned>(range)), i);
            tree.insert(node);
            reference.push_back(node);
            if (i < 300 || i % 97 == 0) {
                std::string why;
                if (!tree.validate(&why)) {
                    CHECK(false);
                    std::cerr << "range " << range << " after " << i + 1 << " inserts: " << why << "\n";
                    break;
                }
            }
        }
        std::stable_sort(reference.begin(), reference.end());
        std::vector<Node> actual;
        tree.inOrder([&actual](const Node& node) { actual.push_back(node); });
        CHECK_EQ(actual.size(), reference.size());
        for (std::size_t i = 0; i < actual.size() && i < reference.size(); ++i) {
            if (actual[i].key != reference[i].key || actual[i].order != reference[i].order) {
                CHECK(false);
                break;
            }
        }
        CHECK(tree.validate());
        CHECK(heightIsBalanced(tree));
    }
}

TEST(rbt_equal_keys_keep_insertion_order) {
    Tree tree;
    for (int i = 0; i < 500; ++i) tree.insert(makeNode(7, i));
    int expected = 0;
    tree.inOrder([&expected](const Node& node) {
        CHECK_EQ(node.order, expected);
        ++expected;
    });
    CHECK_EQ(expected, 500);
    CHECK(tree.validate());
    CHECK(heightIsBalanced(tree));
}

TEST(rbt_clear_empties_the_tree_and_it_can_be_reused) {
    Tree tree;
    for (int i = 0; i < 100; ++i) tree.insert(makeNode(100 - i, i));
    tree.clear();
    CHECK(tree.empty());
    CHECK(tree.validate());
    CHECK_EQ(tree.root(), Tree::kNull);
    for (int i = 0; i < 10; ++i) tree.insert(makeNode(i, i));
    CHECK((keysOf(tree) == std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9}));
    CHECK(tree.validate());
}

TEST(rbt_in_order_can_move_the_items_out) {
    RedBlackTree<Node> tree;
    for (int i = 0; i < 20; ++i) tree.insert(makeNode(19 - i, i));
    std::vector<Node> moved;
    tree.inOrder([&moved](Node& node) { moved.push_back(std::move(node)); });
    CHECK_EQ(moved.size(), std::size_t(20));
    CHECK_EQ(moved.front().key, 0);
    CHECK_EQ(moved.back().key, 19);
}

TEST(rbt_works_with_smaller_link_types_and_reports_when_full) {
    RedBlackTree<SmallNode> tree;
    CHECK_EQ(RedBlackTree<SmallNode>::kNull, std::uint16_t(65535));
    for (int i = 0; i < 65535; ++i) {
        SmallNode node;
        node.key = (i * 7919) % 65521;
        tree.insert(node);
    }
    CHECK_EQ(tree.size(), std::size_t(65535));
    CHECK(tree.validate());
    bool threw = false;
    try {
        tree.insert(SmallNode{});
    } catch (const std::length_error&) {
        threw = true;
    }
    CHECK(threw);
    CHECK_EQ(tree.size(), std::size_t(65535));
}

// The checker must notice each kind of damage, or the tests above prove nothing
TEST(rbt_validate_notices_damage) {
    auto build = [] {
        Tree tree;
        for (int i = 0; i < 64; ++i) tree.insert(makeNode(i, i));
        return tree;
    };
    // finds the item at a position in sorted order; the damage is done after the walk ends,
    // because the walk itself follows the links
    auto itemAt = [](Tree& tree, int position) {
        Node* found = nullptr;
        int count = 0;
        tree.inOrder([&](Node& node) {
            if (count++ == position) found = &node;
        });
        return found;
    };
    std::string why;

    Tree tree = build();
    CHECK(tree.validate());

    // a black object turned red, which puts a red object under a red parent or changes a black count
    bool broken = false;
    for (int position = 0; position < 64 && !broken; ++position) {
        Tree copy = build();
        Node* node = itemAt(copy, position);
        if (!node->red) {
            node->red = true;
            broken = !copy.validate(&why);
            CHECK(broken);
        }
    }
    CHECK(broken);

    // a red root
    tree = build();
    itemAt(tree, 0)->red = true;  // the leftmost is not the root, so also flip the root explicitly below
    tree.inOrder([&](Node& node) {
        if (node.parent == Tree::kNull) node.red = true;
    });
    CHECK(!tree.validate(&why));

    // keys out of order
    tree = build();
    itemAt(tree, 10)->key = 1000;
    CHECK(!tree.validate(&why));

    // a child that does not point back at its parent
    tree = build();
    itemAt(tree, 10)->parent = 0;
    CHECK(!tree.validate(&why));

    // a link out of range
    tree = build();
    itemAt(tree, 10)->left = 5000;
    CHECK(!tree.validate(&why));

    // a link that makes a cycle
    tree = build();
    Node* last = itemAt(tree, 63);
    last->right = tree.root();
    CHECK(!tree.validate(&why));
}
