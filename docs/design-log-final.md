# Final Project Design Log

**Author:** Saqib Syed

**P2 code used:** my own

**P3 code used:** my own

Tools used: ChatGPT/Codex for explaining any issues and test review as well as for finding any bugs for guidance. CLion for editing and running tests; WSL Ubuntu, CMake, and GCC for building; CTest, AddressSanitizer, and UndefinedBehaviorSanitizer for validation;

## 1. LRU Cache: Why get and put Are O(1)

I used an LRU cache implemented with a hash map and a doubly linked list. The hash map provides with average O(1) access and the linked list maintains the order of use. The head is the most recently used and the tail is the least recently used.

If get() finds a middle node then I remove it by setting the previous node's next pointer to point to the next node and the next node's previous pointer to point to the previous node. Then set the accessed node's previous to null and its next to the current head, update the old head's previous and make the accessed node the new head. If the accessed node was the tail then the tail pointer is updated.

When put() inserts a new entry into a full cache the new node is first inserted into the hash map, then attached to the head. Its prev is null, its next is the old head and the old head’s prev points back to it. The head pointer is updated. The old tail is then detached, the tail pointer is updated, its key is removed from the map and the node is deleted.

The operations involve a fixed number of pointer updates and on average O(1) hash map operations. get() and put() both have average O(1) complexity.

## 2. Heap and top_k

I applied top_k by using a min heap which holds at most k elements. When the heap reaches capacity, each new value is compared against the smallest value in the heap. The larger values will then replace the smallest values and the smaller values are simply discarded.

This is an O(n log k) approach as the algorithm looks at n elements and the cost of the adjustment is O(log k).

I benchmarked both approaches using 100,000 random values with k=10. The heap took 15.102ms and the approach which sorted the values took 118.161ms. The heap was around 7.82 times faster and produced the same ten largest values in both cases.

These results do support the use of a bounded heap rather than sorting everything when k is small relative to n.

## 3. BST Height

I measured the BST height having measured the ID’s from 1 to 1000 in both a sequential and a shuffled order. Sequential gave a height of 1,000 and shuffled gave a height of 25.

Sequential IDs cause the unbalanced BST to degenerate (every new value is greater than the previous value). Each node becomes the right child of the previous node and you end up with a structure which is effectively a linked list.

This makes worst case find() operations O(n) as finding an element could require traversal of every node.

I'd improve this by using an AVL tree or a red-black tree (both of which maintain balance automatically).

## 4. Three Colors in DFS

I used three colours to track the nodes. White meant the node had not been visited, grey meant it was being explored and black meant its exploration was complete.

The difference between grey and black is essential for accurate cycle detection. Reaching a grey node is the indication of a cycle (that node is still on the current recursion stack). Reaching a black node does not indicate a cycle

A diamond graph with edges A->B, A->C, B->D and C->D. DFS could finish D via B before it got to D again via C. If every visited node was considered to be a cycle then this graph would fail.

With three colours D is black when we get back to it, so the graph is accepted.

## 5. Inverted Index vs. Linear Scan

I used an inverted index to link each word to the list of document IDs which contained it.

For benchmarking I created a set of 100, 1000 and 5000 docs. Every 4th doc had "alpha beta" in it and the rest had "gamma delta". I did 200 searches for "alpha" per collection with the result limit being the same as the number of docs. Both search implementations used identical queries and limits, and I compared their returned vectors

| Documents | Index (ms/query) | Linear (ms/query) |
|---|---:|---:|
| 100 | 0.21562 | 2.02064 |
| 1,000 | 1.28733 | 16.7675 |
| 5,000 | 6.0744 | 77.7236 |

The indexed approach was c.9.37x faster at 100 docs, c.13.02x at 1,000 and c.12.80x at 5,000.

Results show that indexing is an advantage as the collection grows. The inverted index takes up extra memory in the form of its postings lists and requires extra processing when documents are added. A linear scan has lower storage overhead

## 6. Threat Model

The default policy chain will of course protect against a number of undesirable commands. It can be used to deny a restricted command prior to allowing a sensitive one. The project does however simulate the commands so nothing actually runs. If it were to actually execute then an allowed interpreter such as python3 could still run the code.

## 7. What I Would Design Differently

If I did it again I'd go with a self balancing BST as the height constraint really did highlight the impact of insertion order on performance. An AVL or red black tree would be better in terms of worst case lookup performance. I'd also improve the benchmarking by doing multiple independent runs and reporting the median run time. For the inverted index I'd look at more efficient postings list storage to reduce memory usage as the document collection grows.

The final validation included 31 out of 31 tests passing, along with all four CTest suites passing. Warnings were treated as errors, and AddressSanitizer and UndefinedBehaviorSanitizer were enabled. The results provide evidence that the implementations behave correctly under the tested conditions