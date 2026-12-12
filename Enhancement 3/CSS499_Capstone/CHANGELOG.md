# Enhancement Three: databases

The catalog is now stored in a SQLite database, so it is still there the next time the program
runs. The database enforces the course rules itself, loading a file is one transaction, and the
prerequisite chain is one recursive query.

Added
- include/abcu/SqliteCourseRepository.h, src/SqliteCourseRepository.cpp: SqliteCourseRepository, the
  CourseRepository that stores courses in SQLite (schema, constraints, transactions, prepared statements)
- third_party/sqlite/: the SQLite 3.54.1 amalgamation and a note on where it came from and how it is built
- tests/test_sqlite_repository.cpp: persistence, constraints written to the file directly, rollback,
  the recursive query, SQL injection, query plans, storage failures, and the menu on a database

Changed
- CourseRepository.h: prerequisiteChain, RepositoryError, and the rule that a rejected call returns
  false while a storage failure throws
- InMemoryCourseRepository (header and source): prerequisiteChain
- CatalogService (header and source): the chain comes from the repository, courseCount, and storage
  failures are reported in the result of load, add, edit, and remove
- Validator (header and source): wouldCreateCycle uses the repository's prerequisite chain
- Menu (header and source): Load Data asks before it replaces courses that are already stored
- main.cpp: stores courses in SQLite; takes the database file as a second argument
- tests/test_repository.cpp: the repository contract tests also run on the SQLite repository, and a
  contract test for prerequisiteChain was added
- benchmarks/partition_bench.cpp: a call to a function that does not exist was removed
- CMakeLists.txt, CSS499_Capstone.vcxproj and .filters: SQLite and the new files

Running
- abcu_advisor [csv file] [database file]; the database defaults to abcu_courses.db in the working
  directory and is created on first use. Delete the file to start again, or pass :memory: to keep nothing.
- The Visual Studio project and CMake both build SQLite from third_party/sqlite; nothing has to be installed.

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
