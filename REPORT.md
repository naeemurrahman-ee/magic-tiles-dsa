# DSA Lab Report — Magic Tiles Game in C++

**Name:** ______________  **Roll No:** ______________  **Class/Section:** ______________

> This is the short lab summary. The complete **Complex Engineering Problem
> (CEP) + Lab Design Project report** — with Big-O analysis, empirical
> benchmarks (100 to 50,000 records), charts, architecture diagrams, unit-test
> and playtest logs, screenshots, full source listings, viva Q&A and the AI
> Usage Disclosure Log — is in **`docs/CEP_Report_EE203.pdf`** (and the editable
> **`docs/CEP_Report_EE203.docx`**).

## 1. Objective

To design and implement a graphical "Magic Tiles" rhythm game in C++ that
applies the data structures studied in the DSA lab — arrays, queue, linked
list, stack, hash table, binary search tree, graph and sorting algorithms — in
a real, working application rather than as isolated exercises. The graphics
library used is SFML 2.6; all core data structures and algorithms are
implemented from scratch in `src/DataStructures.h`.

## 2. Game description

Black tiles fall down four lanes. The player presses `D`, `F`, `J` or `K`
(or `1`–`4`, or clicks a lane) when a tile crosses the hit line. Timing is
judged as PERFECT / GREAT / GOOD and scored accordingly, with a bonus for
consecutive hits (combo). A wrong press or a missed tile costs one of three
lives. Tiles fall faster as the score grows. Each lane plays a different
musical note, generated in code, so no audio files are needed. The player's
best score is stored and a leaderboard is shown at game over.

## 3. Data structures and where they are used

### 3.1 Queue — upcoming tiles
Tile lanes are taken from ready-made musical patterns and enqueued in a
linked-list queue. The game dequeues one lane at a time to spawn a tile.
A queue is the correct choice because tiles must appear in exactly the order
they were scheduled — first in, first out. Both `enqueue` and `dequeue` are
O(1) because the queue keeps pointers to both the front and the rear node.

### 3.2 Singly linked list — tiles on screen
Every falling tile is a node in a linked list. New tiles are appended at the
tail in O(1). When a tile is hit or falls off the bottom, its node is deleted
from wherever it is in the list — no shifting of other elements, unlike an
array. Each frame the list is traversed once to move and draw all tiles,
which is O(n) for the small number of tiles on screen.

### 3.3 Stack — hit history and Undo
Every successful hit pushes a record (lane, points, previous combo) onto a
stack. Pressing `U` pops the top record, subtracts its points, restores the
combo and puts the tile back. Undo is naturally a stack operation: only the
most recent action can be reversed first (last in, first out). Push and pop
are O(1).

### 3.4 Hash map — best scores
Player best scores are stored in a hash table with separate chaining and the
djb2 string hash. The bucket array starts at 53 prime buckets and grows to the
next prime (roughly doubling) whenever the load factor would exceed 0.75, so
the average chain length stays below 1.5 and lookup/update is O(1) expected
for any number of players. Scores are also saved to `leaderboard.txt` so they
survive between runs.

### 3.5 Binary search tree — leaderboard
To display the leaderboard, every (name, score) pair from the hash map is
inserted into a BST keyed by score. A reverse in-order traversal
(right → root → left) visits the scores from highest to lowest, giving a
sorted leaderboard without calling a sorting function. Insertion is O(log n)
on average and O(n) worst case if keys arrive in sorted order.

### 3.6 Arrays / 2-D pattern matrix
Fixed-size data — the four lanes, their keys and colours, and the tile
patterns — is stored in arrays, giving O(1) access by lane index. The eight
ready-made patterns form an 8 × 8 matrix of lane indices (8 patterns × 8
steps); each row is one scheduled wave of tiles.

### 3.7 Graph — pattern scheduling (BFS / DFS)
The eight tile patterns form the vertices of a directed graph built as an
adjacency list. An edge i → j is added when the last lane of pattern i and
the first lane of pattern j differ by at most one lane (a comfortable hand
movement). At startup a DFS checks that all 8 patterns are reachable. During
play, `refillQueue()` runs BFS from the previous pattern and chooses among the
nearest patterns in BFS order, so consecutive patterns require the fewest
transitions. BFS/DFS are both O(V + E) time and O(V) extra space; BFS is used
for scheduling because it also guarantees the shortest transition path.

### 3.8 Sorting algorithms and CEP benchmark
Two custom sorting algorithms rank the leaderboard entries: Insertion Sort
(O(n²) worst case, in-place, no extra memory) and Merge Sort (O(n log n) worst
case, O(n) temporary buffer). `rebuildLeaderboard()` uses Insertion Sort for
≤16 entries and Merge Sort otherwise, and cross-checks the result against the
ScoreBST output. The CEP benchmark (`benchmarks/benchmark.cpp`) measures these
three ranking approaches, Linear/Binary search vs. HashMap lookup, and BFS vs.
DFS grid pathfinding for N = 100 to 50,000 records. Full results, charts and
analysis are in `docs/CEP_Report_EE203.pdf` Section 6 and
`docs/benchmarks/benchmark_results.csv`.

## 4. Complexity summary

| Operation | Structure / Algorithm | Time |
|---|---|---|
| Enqueue / dequeue a tile lane | Queue | O(1) |
| Spawn a tile (append) | Linked list | O(1) |
| Move + draw all tiles (per frame) | Linked list | O(n), n = tiles on screen |
| Find hittable tile in a lane | Linked list | O(n) |
| Delete a hit / missed tile | Linked list | O(n) worst case |
| Push hit / undo hit | Stack | O(1) |
| Get / update a player's best score | Hash map (chaining, rehash at load > 0.75) | O(1) average |
| Insert score into leaderboard tree | BST | O(log n) average, O(n) worst |
| Produce sorted leaderboard | BST reverse in-order traversal | O(n) |
| Rank leaderboard entries | Insertion Sort (≤16 entries) | O(n²) worst, O(1) extra |
| Rank leaderboard entries | Merge Sort (>16 entries) | O(n log n), O(n) extra |
| Build / BFS / DFS on pattern graph | Graph (adjacency list) | O(V + E), O(V) extra |

Memory usage is O(n) in the number of tiles, hits and players; every node
allocated with `new` is freed with `delete` (destructors clean up each
structure), so there are no memory leaks.

## 5. Program flow

1. **Menu** — player types a name; their best score is fetched from the
   hash map.
2. **Playing** — a timer dequeues lanes and spawns tiles; tiles move down
   each frame; key presses are matched against the linked list; hits push
   onto the stack; misses and wrong presses reduce lives; speed increases.
3. **Paused** — update stops, state is preserved.
4. **Game over** — best score is updated in the hash map, saved to file,
   and the BST + adaptive sort produce the sorted top-5 leaderboard.

## 6. Testing

`tests/test_dsa.cpp` contains 42 assertions covering every structure: FIFO
order of the queue, LIFO order of the stack, tile insertion/search/deletion/
miss counting in the linked list, hash map insert/update/best-score behaviour,
1,000-key growth/rehashing, BST leaderboard ordering, graph BFS/DFS/
shortest-path/disconnected cases, and insertion-sort vs. merge-sort
equivalence. All tests pass (`All DSA tests passed.`).

Gameplay was verified with the automated playtest
(`MagicTiles.exe --playtest ..\docs\screenshots`), which drives the real
`update`, `pressLane`, `undoLastHit` and pause logic and captures six
screenshots (menu, gameplay, undo, paused, long combo, game over). The log is
in `docs/logs/playtest_log.txt`; the screenshots are in `docs/screenshots/`.

## 7. Possible viva questions (with answers)

**Q: Why a queue for spawning tiles and not an array?**
Tiles are consumed in the order they are scheduled, and new patterns are
added while old ones are still being used. A queue gives O(1) insertion at
the rear and O(1) removal at the front; an array would need shifting or
circular-index bookkeeping.

**Q: Why a linked list for falling tiles?**
Tiles are constantly inserted and deleted from the middle (hit or missed).
In a linked list deletion is just re-linking pointers; in an array every
deletion shifts the remaining elements. We never need random access to a
tile, only sequential traversal, which is what a linked list is good at.

**Q: Why is Undo a stack?**
Because actions must be undone in reverse order — the last hit is undone
first. That is exactly LIFO behaviour.

**Q: How does your hash map handle collisions and growth?**
By separate chaining: each bucket holds a linked list of entries that hashed
to it, and lookup walks that short chain comparing keys. When the load factor
would exceed 0.75 the bucket array doubles to the next prime and all entries
are re-linked, keeping chains short so get/put stay O(1) average.

**Q: How is the leaderboard sorted without a sort function?**
Scores are inserted into a BST. In-order traversal of a BST visits keys in
sorted order; traversing right-root-left gives descending order. The code also
cross-checks this with the custom adaptive Insertion/Merge sort.

**Q: What is the worst case of your BST, and when does it happen?**
O(n) per insertion if scores are inserted in already-sorted order, making
the tree degenerate into a linked list. With real game scores this is
unlikely; a balanced tree (AVL/red-black) would guarantee O(log n).

**Q: Why is there a graph in a rhythm game?**
Vertices are the 8 tile patterns and edges connect patterns that are easy to
play back-to-back (last lane of the old pattern within one lane of the first
lane of the new one). BFS order picks the next pattern requiring the fewest
transitions; DFS at startup proves all patterns are reachable. In the
benchmark, BFS vs. DFS on 50,000-vertex grids shows both run in O(V + E) but
BFS returns the 449-step shortest path while DFS returns a 24,851-step path.

**Q: Insertion Sort or Merge Sort — which is better?**
Insertion Sort is faster for tiny lists and uses no extra memory, but is
O(n²): 4,029 ms for 50,000 records. Merge Sort is O(n log n) in all cases:
15.12 ms for the same input, using a 1,953 KB temporary buffer. The game uses
Insertion Sort for ≤16 leaderboard entries and Merge Sort above 16.

**Q: What happens to memory when the game ends?**
Each structure's destructor walks its nodes and deletes them, so all
dynamically allocated memory is released.

**Q: How would you add a new feature, e.g. two tiles at the same time?**
Enqueue pairs of lanes, or spawn two tiles from one dequeue; the linked
list already supports any number of simultaneous tiles.

## 8. Conclusion

The project shows that the lab data structures are not academic exercises:
the queue schedules gameplay, the linked list manages live game objects, the
stack implements undo, the hash map stores player records, the BST and custom
sorts rank the leaderboard, and the graph with BFS/DFS schedules smooth
pattern transitions — each chosen because its access pattern matches the
problem and confirmed by Big-O analysis and benchmarks.
