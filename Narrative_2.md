---
title: "Enhancement Two: Algorithms and Data Structures"
---

{% include nav.html %}

# Enhancement Two: Algorithms and Data Structures

Chris Helm  
Southern New Hampshire University  
CSS499 Computer Science Capstone  
Ramsey Kraya  
November 29, 2026

**Code:** [Enhancement 2 source]({{ site.github.repository_url }}/tree/main/Enhancement_2/CSS499_Capstone) · **Word version:** [Download (.docx)](Word_Documents/Helm%20Christopher%20Narrative%202.docx)

## The Artifact

The artifact is the ABCU course advising program from CS 300. It is a C++ console application that loads a course catalog from a CSV file, validates it, lists the courses in order, looks one up, adds, edits and removes courses, and prints every prerequisite of a course. This milestone starts from the layered version I built in Enhancement One, where a CourseRepository interface separates storage from the rest of the program. This enhancement replaces what sits behind that interface: how the courses are stored and how they are sorted.

## Inclusion Justification and Improvements

I chose this artifact because its main job is keeping a list sorted, and the original did that badly. It sorted the whole list again after every insert. I rebuilt that approach as a baseline, using std::sort instead of the original merge sort and the current Course class, so the absolute times are not the original program’s. Sorting again after every insert took 143 ms for 1,000 courses and 4,624 ms for 5,000. That is 32 times as long for 5 times the courses, and n² log n predicts about 31. The Enhancement One version keeps a sorted vector and shifts elements on every insert. Rebuilt the same way, it took 137 ms for 5,000 courses, 2,049 ms for 20,000 and 49,605 ms for 100,000.

The enhancement is PartitionSort, a sorting algorithm of my own design that does a lot of its work up front to save time later. A class that wants to be sorted supplies a partition list in sorted order, a partition for each object, a function that works out an object’s partition from its sort data, and an operator\< that compares the sort data. The operator\< is where a primary variable and fallback variables are handled, because the fallbacks only decide the order when the primary values are equal. PartitionSort builds a hash map with one empty tree for each partition. Each object is hashed by its stored partition to its tree, with no key comparisons, and inserted there. To read the sorted result, the algorithm walks the partition list in order and reads each tree in order. The trees are then emptied and keep their memory, so the next sort can reuse them. The components that show the algorithms and data structures work are:

- PartitionSortable.h: the interface a class must provide, written as C++ concepts so the compiler rejects a class that is missing a piece. The pieces are the partition list, a partition for each object, the link fields and color flag the tree needs, the extraction function and operator\<.
- RedBlackTree.h: a red-black tree stored in one vector. There is no node class. The left, right and parent links are positions in the vector and live inside the objects being sorted, and the position of the root is stored next to the vector. Insertion recolors and rotates by rewriting positions, so no object moves. Equal objects keep their input order, and reading follows the parent links instead of using recursion. Height stays at or below 2 log₂(n + 1), so no input order can make a tree degenerate. A checker tests every rule.
- FibonacciHash.h and HashMap.h: a generic hash map. A key is reduced to an integer, then multiplied by 2⁶⁴ divided by the golden ratio with the top bits kept as the bucket. Collisions use linear probing, and the table stays at most half full, so a collision costs speed and never correctness. Keys can be integers, floats, doubles, strings or character arrays.
- PartitionSort.h: the algorithm. Setup costs O(k) for k partitions. Sorting costs O(n + k + Σ nⱼ log nⱼ), where nⱼ is the number of objects in partition j. When the objects spread well, every tree is small and the cost approaches O(n + k). If they all land in one partition it is one balanced tree, O(n log n). An object whose partition is not in the list throws an error instead of being dropped.
- Course.h and InMemoryCourseRepository.h: Course implements the interface with a list of 676 two-letter partitions, AA through ZZ, and the rule that a course’s partition is the first two letters of its course number. The repository keeps courses in a hash table and sorts with PartitionSort when a sorted list is requested.
- Testing: 120 tests and about 314,000 checks, including random operations compared against std::map, a checker for every red-black tree rule, and sorts compared against std::stable\_sort for five different classes with character, double, integer and character-array partitions. I also broke the code on purpose in twelve ways, such as leaving out a recolor, dropping a parent link in a rotation and reading the partitions in reverse. Each break made the tests fail or stop. The tests ran clean under AddressSanitizer and UndefinedBehaviorSanitizer.

I measured PartitionSort against std::sort on valid course numbers (four capital letters and three digits) in random order. The same numbers were sorted with the 2-letter list (676 partitions) and with a 4-letter list (456,976 partitions), and the output of every method was checked against std::sort’s. Comparison counts are exact and do not depend on the machine. Timings are medians of repeated runs, taken in a release build with GCC 13.3 on a 2.1 GHz Xeon under Linux, so they will differ on another machine, and small differences should not be read as meaningful. The std::sort baseline sorts the same records PartitionSort sorts, which carry the links and the partition.

### Table 1: Sorting well-spread course numbers (ms, the sort only)

| **Numbers** | **std::sort** | **2 letters** | **4 letters** | **Comparisons per number (std::sort / 2 / 4)** |
| --- | ---: | ---: | ---: | ---: |
| 10,000 | 2.9 | 1.3 | 31.7 | 16.18 / 2.79 / 0.01 |
| 100,000 | 36.5 | 29.2 | 54.9 | 19.72 / 5.98 / 0.11 |
| 1,000,000 | 447.0 | 963.6 | 547.1 | 24.26 / 9.35 / 0.86 |

*Building the 4-letter map (456,976 empty trees) and extracting the partitions took 68 ms at 10,000**, 69 ms a**t 100,000 numbers and 58 ms at 1,000,000**. For the 2-letter list the same work took 0.1 ms**, 0.6 ms and 10 ms.*

### Table 2: Every number starts with CS (ms, the sort only)

| **Numbers** | **std::sort** | **2 letters** | **4 letters** | **Largest partition (2 letters / 4 letters)** |
| --- | ---: | ---: | ---: | ---: |
| 10,000 | 3.7 | 3.4 | 43.5 | 10,000 / 27 |
| 100,000 | 36.7 | 46.4 | 65.6 | 100,000 / 187 |

*Only 676,000 numbers can start with the same two letters, so this set stops at 100,000.*

### Table 3: Loading n courses: keeping the list sorted on every insert versus sorting once (ms, one run each)

| **Courses** | **Sort after every insert** | **Sorted vector, shift** | **Repository, one sort** |
| --- | ---: | ---: | ---: |
| 1,000 | 143.2 | 4.8 | 0.3 |
| 5,000 | 4,624.1 | 136.8 | 1.8 |
| 20,000 | – | 2,049.3 | 9.2 |
| 100,000 | – | 49,605.1 | 78.9 |
| 1,000,000 | – | – | 1,934.6 |

*This table illustrates the loading code design improvements**. The first two columns keep the list sorted while courses are added, which is the bad design**. The last column adds everything to a hash table and sorts once at the end**. A different sort at the end would give a similar result**. A dash means the approach was not run at that size because it takes too long**. The repository time includes the hash table inserts and one sorted listing.*

The results of the tests are mixed. With the 2-letter list, PartitionSort sorted 10,000 numbers in 1.3 ms against 2.9 ms for std::sort on the same records, and 100,000 numbers in 29.2 ms against 36.5 ms. At 1,000,000 numbers it took 963.6 ms against 447.0 ms. The 4-letter list reversed the pattern: at 1,000,000 numbers its sort took 547.1 ms, 57% of the 2-letter time, but it was still slower than std::sort, and at 10,000 numbers it took 31.7 ms against 1.3 ms for the 2-letter list. Comparisons per number fell from 24.26 for std::sort to 9.35 with 2 letters and 0.86 with 4 letters at 1,000,000 numbers. When every number starts with CS, the 2-letter list puts all of them in one tree, and at 100,000 numbers it took 46.4 ms against 36.7 ms for std::sort. The output was correct in every case. Table 3 shows that sorting once instead of keeping the list sorted on every insert fixes the original design.

The partition list is the setting that matters. A longer list makes every tree smaller, but each partition costs something to create and to visit, and the 4-letter list at 10,000 numbers visits 456,976 partitions to read out 9,882 occupied ones. The test lists contain every two-letter and four-letter combination, including ones no department would use. A list for a real catalog would hold only partitions that exist in the data. I did not test that. Analyzing the data for clusters and customizing the partition list to break them up is beyond the scope of this enhancement.

## Course Outcomes

- **Outcome 3 (algorithmic solutions and trade-offs): met:** I designed the structure, stated its cost, measured it against std::sort and the earlier approaches, and recorded where it loses: at 1,000,000 numbers, and when many numbers share a partition.
- **Outcome 4 (well-founded techniques and tools): met:** The enhancement has a unit test suite, a checker for the tree rules, a benchmark that verifies its own output, CMake targets, the C++23 concepts that enforce the interface, and a clean run under AddressSanitizer and UndefinedBehaviorSanitizer.
- **Outcome 2 (communication): met for written work:** The code comments and this narrative explain the design to a reader who has not seen it.

## Reflection

The partition list and the extraction function carry the design. The class supplies both, plus operator\<, which compares a primary variable first and falls back to other variables when the primary values are equal. PartitionSort only reads each object’s stored partition, finds that partition’s tree with a hash, and reads the trees back in list order. Because of that, the same code sorts courses, and in the tests it also sorts words by a character partition, readings by a double partition with a fallback variable, scores in descending order, and codes by a character-array partition. The cost of the design is one rule the sort cannot check: the list has to be in the same order as operator\<. If it is not, the output comes out in the wrong order and nothing reports it.

Partition choice sets the speed, and fewer comparisons did not mean less time. At 1,000,000 numbers the 4-letter list cut comparisons from 24.26 per number for std::sort to 0.86, and it still took 547.1 ms against 447.0 ms. The math for PartitionSort, O(n + k + Σ nⱼ log nⱼ), is below n log n when the partitions are small, and it still lost on the clock at that size. Big-O flattens the time complexity to the dominating terms and omits the lower-order terms and constants. Merge sort is also O(n log n) and is usually slower than quicksort for the same reason. Distributing the items is O(1) per item, because each one is hashed straight to its partition. The overhead is in the work around that.

The partition list is meant to be fitted to the data. The tests used a partition for every two-letter or four-letter combination, including ones no department would use, and the 4-letter list at small sizes is not what a release would use. A list that holds only the partitions that exist in the data, with two letters for most of the data and four letters for the clusters that need breaking up, is the kind of tuning the design allows. Because the partition is hashed, its length does not matter. The same idea works for integers: partition at multiples of 100 and split a cluster into steps of 50 or 25, or start at multiples of 1,000 and use 500, 250 or 100 for the clusters. I did not do that analysis, which was outside the scope of this enhancement.

For a large number of applications, I think PartitionSort is faster than std::sort, on the benchmark and on paper. In the tests it beat std::sort on the same records at 10,000 and 100,000 numbers with the 2-letter list, and those wins held after adding the extraction and build time. Ranking athletes by a statistic over a season, television shows by rating over a season, or films by gross or reported budget are data sets where I expect it to be competitive. The cost is the work done up front: extraction when an object is created and again when the partitions change, building the map, and the memory the trees keep between sorts. That matters if a few milliseconds spent creating the sorting structure matter. When the data set grows to the point where overhead dominates, it loses to algorithms with a worse Big-O and less overhead, which is what the 1,000,000-number results show.

The 4-letter list at 1,000,000 numbers put about two numbers in the average partition, and the largest held 11. A self-balancing tree does little for that. It guarantees that a badly chosen list costs speed and never turns quadratic, which matters when many numbers land in one partition, as in the test where every number starts with CS. When the partitions are well spread, the balancing is mostly overhead. I think the remaining overhead is the hash lookup for each item and the insertion work of the links and flags, and I did not profile it. In a later revision I could speed up the sort within the partitions, for example with an insertion sort, even though that raises the Big-O time. If memory access is the limiting factor, that would make the algorithm more innovative but not competitive.

Even fully tuned, I expect PartitionSort to stay slower than the industry standards, quicksort and merge sort, and I accept that. The gap I measured was large enough that testing against a stronger baseline would not have changed this conclusion.

### Challenges

The hardest part was writing the red-black structure and its rotations into an unordered vector. Objects are stored in the order they arrive, so the vector's order says nothing about sorted order, and the tree exists only in the left, right and parent positions kept inside each object. A rotation has to rewrite those positions correctly, without moving any object, and a link that is wrong can sit unnoticed until later inserts expose it. Pointer-based nodes would have made this simpler, but I chose the vector so no object has to be allocated individually. To manage the risk, the tree has a checker that tests every red-black rule, and the tests break the code on purpose in twelve ways to confirm that mistakes get caught.

### Reproducing the numbers

To reproduce the numbers, build with CMake in release mode, then run abcu\_bench -\-csv results.csv. The results I used are saved in benchmarks/results.
