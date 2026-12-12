#pragma once

#include <cstddef>
#include <utility>
#include <vector>

#include "abcu/FibonacciHash.h"

namespace abcu {

/*
 * Class: HashMap<K, V>
 * --------------------
 * A hash table from keys to values. The bucket for a key comes from a Fibonacci hash
 * (see FibonacciHash.h); a key that finds its bucket taken moves to the next bucket
 * (linear probing) until it finds its own key or an empty bucket.
 *
 * The table size is always a power of two and at least twice the number of entries, so
 * probes stay short. It doubles on its own when it fills; call reserve first when the
 * number of entries is known and it will never have to.
 *
 *  - insert, find: O(1) on average
 *  - clear: O(table size)
 *
 * Notes:
 *  - there is no erase, because PartitionSort never removes a partition
 *  - insert may resize the table, which invalidates pointers returned by earlier calls
 *  - K needs a default constructor and ==, and V needs a default constructor and a move
 *    constructor
 */
template <Hashable K, typename V>
class HashMap {
public:
    HashMap() : slots_(kMinSlots) {}

    // Makes room for the given number of entries so that inserting them never resizes the table
    void reserve(std::size_t entries) {
        unsigned bits = bits_;
        while ((std::size_t{1} << bits) < entries * 2) ++bits;
        if (bits != bits_) rebuild(bits);
    }

    /*
     * Method: insert
     * --------------
     * Adds the key if it is not already there. If the key exists, its value is unchanged.
     *
     * Parameters:
     *  - key: the key to add
     *  - value: the value to store under the key
     *
     * Returns:
     *  - the stored value and true if it was added, or the value already stored under
     *    that key and false
     */
    std::pair<V*, bool> insert(const K& key, V value) {
        if ((size_ + 1) * 2 > slots_.size()) rebuild(bits_ + 1);
        const std::size_t slot = locate(key);
        if (slots_[slot].used) return {&slots_[slot].value, false};
        slots_[slot].key = key;
        slots_[slot].value = std::move(value);
        slots_[slot].used = true;
        ++size_;
        return {&slots_[slot].value, true};
    }

    // Returns the value stored under the key, or nullptr if there is none
    V* find(const K& key) {
        const std::size_t slot = locate(key);
        return slots_[slot].used ? &slots_[slot].value : nullptr;
    }
    const V* find(const K& key) const {
        const std::size_t slot = locate(key);
        return slots_[slot].used ? &slots_[slot].value : nullptr;
    }

    // Calls visit(key, value) for every entry, in no particular order; the values may be changed
    template <typename Visit>
    void forEach(Visit&& visit) {
        for (Slot& slot : slots_) {
            if (slot.used) visit(std::as_const(slot.key), slot.value);
        }
    }

    std::size_t size() const noexcept { return size_; }
    std::size_t bucketCount() const noexcept { return slots_.size(); }

    // Removes every entry; the table keeps its size
    void clear() {
        for (Slot& slot : slots_) slot = Slot{};
        size_ = 0;
    }

private:
    static constexpr unsigned kMinBits = 4;
    static constexpr std::size_t kMinSlots = std::size_t{1} << kMinBits;

    struct Slot {
        K key{};
        V value{};
        bool used = false;
    };

    // Returns the bucket holding the key, or the empty bucket where it belongs
    std::size_t locate(const K& key) const {
        const std::size_t mask = slots_.size() - 1;
        std::size_t slot = fibonacciIndex(toInteger(key), bits_);
        while (slots_[slot].used && !(slots_[slot].key == key)) slot = (slot + 1) & mask;
        return slot;
    }

    // Moves every entry into a new table of 2^bits buckets
    void rebuild(unsigned bits) {
        std::vector<Slot> old(std::size_t{1} << bits);
        old.swap(slots_);
        bits_ = bits;
        for (Slot& slot : old) {
            if (!slot.used) continue;
            const std::size_t target = locate(slot.key);
            slots_[target] = std::move(slot);
        }
    }

    std::vector<Slot> slots_;
    unsigned bits_ = kMinBits;
    std::size_t size_ = 0;
};

}  // namespace abcu
