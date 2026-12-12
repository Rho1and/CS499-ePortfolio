# Enhancement Two: algorithms and data structures

The course advisor's sorting is replaced by PartitionSort, a partition-based sorting algorithm
built from three generic parts: a vector-backed red-black tree, a Fibonacci-hash map, and the
algorithm that uses them. The language standard is now C++23 (CMake and the Visual Studio project).

Added
- include/abcu/PartitionSortable.h: the concepts (TreeNode, PartitionSortable) a class must satisfy to be sorted
- include/abcu/RedBlackTree.h: RedBlackTree<T>, a red-black tree stored in one vector; the links live in the objects
- include/abcu/FibonacciHash.h, include/abcu/HashMap.h: HashMap<K, V> with Fibonacci hashing and linear probing
- include/abcu/PartitionSort.h: PartitionSort<T>, the algorithm
- tests/test_red_black_tree.cpp, tests/test_hash_map.cpp, tests/test_partition_sort.cpp
- benchmarks/partition_bench.cpp and benchmarks/results/ (2-letter against 4-letter partitions, loading a catalog)

Changed
- Course (header and source): implements the PartitionSortable interface (676 two-letter partitions)
- InMemoryCourseRepository (header and source): a hash table of courses that sorts with PartitionSort on request
- CourseRepository.h: documentation of the partition rule only
- tests/test_repository.cpp: tests for the new repository; tests/test_framework.h: comment only
- CMakeLists.txt, CSS499_Capstone.vcxproj and .filters: new files, C++23, benchmark target (abcu_bench)

The previous versions of the changed files are in Original_Enhancement_One/.
Benchmarks build with CMake only (cmake -DCMAKE_BUILD_TYPE=Release).
