// ============================================================================
//  DataStructures.h
//  Custom data structures for the Magic Tiles DSA lab project.
//
//  Everything in this file is implemented from scratch (no std::queue,
//  std::stack, std::unordered_map or std::map) so that each structure can be
//  explained and defended in the viva.
//
//  Structure        Used for in the game
//  ---------------  ----------------------------------------------------------
//  Queue<T>         Upcoming tile lanes waiting to spawn (FIFO order)
//  TileList         Tiles currently falling on the screen (linked list)
//  Stack<T>         History of hits, so the last hit can be undone (LIFO)
//  HashMap          Player name  ->  best score   (chaining hash table)
//  ScoreBST         Leaderboard ranking (in-order traversal = sorted scores)
// ============================================================================
#ifndef DATA_STRUCTURES_H
#define DATA_STRUCTURES_H

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

// ----------------------------------------------------------------------------
//  Queue<T>  --  linked-list based FIFO queue
//  enqueue O(1), dequeue O(1), front O(1)
// ----------------------------------------------------------------------------
template <typename T>
class Queue {
private:
    struct Node {
        T data;
        Node* next;
        explicit Node(const T& value) : data(value), next(nullptr) {}
    };
    Node* frontNode;   // oldest element, removed first
    Node* rearNode;    // newest element, inserted last
    std::size_t count;

public:
    Queue() : frontNode(nullptr), rearNode(nullptr), count(0) {}
    ~Queue() { clear(); }
    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;

    bool empty() const { return count == 0; }
    std::size_t size() const { return count; }

    // Add an element at the rear of the queue.               O(1)
    void enqueue(const T& value) {
        Node* node = new Node(value);
        if (rearNode == nullptr) {
            frontNode = rearNode = node;      // first element
        } else {
            rearNode->next = node;
            rearNode = node;
        }
        ++count;
    }

    // Remove and return the element at the front.            O(1)
    // Caller must check empty() first.
    T dequeue() {
        Node* old = frontNode;
        T value = old->data;
        frontNode = frontNode->next;
        if (frontNode == nullptr) rearNode = nullptr;
        delete old;
        --count;
        return value;
    }

    void clear() {
        while (frontNode != nullptr) {
            Node* old = frontNode;
            frontNode = frontNode->next;
            delete old;
        }
        rearNode = nullptr;
        count = 0;
    }
};

// ----------------------------------------------------------------------------
//  Stack<T>  --  linked-list based LIFO stack
//  push O(1), pop O(1), top O(1)
// ----------------------------------------------------------------------------
template <typename T>
class Stack {
private:
    struct Node {
        T data;
        Node* next;
        explicit Node(const T& value) : data(value), next(nullptr) {}
    };
    Node* topNode;
    std::size_t count;

public:
    Stack() : topNode(nullptr), count(0) {}
    ~Stack() { clear(); }
    Stack(const Stack&) = delete;
    Stack& operator=(const Stack&) = delete;

    bool empty() const { return count == 0; }
    std::size_t size() const { return count; }

    void push(const T& value) {               // O(1)
        Node* node = new Node(value);
        node->next = topNode;
        topNode = node;
        ++count;
    }

    // Remove and return the top element. Caller checks empty() first.
    T pop() {                                 // O(1)
        Node* old = topNode;
        T value = old->data;
        topNode = topNode->next;
        delete old;
        --count;
        return value;
    }

    void clear() {
        while (topNode != nullptr) {
            Node* old = topNode;
            topNode = topNode->next;
            delete old;
        }
        count = 0;
    }
};

// ----------------------------------------------------------------------------
//  Tile + TileList  --  singly linked list of the tiles on screen
//
//  A linked list fits falling tiles well: new tiles are added at one end,
//  hit / missed tiles are deleted from the middle, and every frame we simply
//  walk the list once to move and draw each tile. No shifting of elements
//  (which an array would need on every deletion).
// ----------------------------------------------------------------------------
struct Tile {
    int lane;        // 0..3, which of the four lanes the tile is in
    float y;         // vertical position of the tile's top edge (pixels)
};

class TileList {
public:
    struct Node {
        Tile tile;
        Node* next;
        Node(int lane, float y) : tile{lane, y}, next(nullptr) {}
    };

private:
    Node* headNode;
    Node* tailNode;
    std::size_t count;

public:
    TileList() : headNode(nullptr), tailNode(nullptr), count(0) {}
    ~TileList() { clear(); }
    TileList(const TileList&) = delete;
    TileList& operator=(const TileList&) = delete;

    bool empty() const { return count == 0; }
    std::size_t size() const { return count; }
    Node* head() { return headNode; }
    const Node* head() const { return headNode; }

    // Append a newly spawned tile at the tail.               O(1)
    void add(int lane, float y) {
        Node* node = new Node(lane, y);
        if (tailNode == nullptr) {
            headNode = tailNode = node;
        } else {
            tailNode->next = node;
            tailNode = node;
        }
        ++count;
    }

    // Delete one specific node (a tile that was hit).        O(n) worst case
    void removeNode(Node* target) {
        Node* prev = nullptr;
        Node* cur = headNode;
        while (cur != nullptr && cur != target) {
            prev = cur;
            cur = cur->next;
        }
        if (cur == nullptr) return;           // not found
        if (prev == nullptr) headNode = cur->next;
        else                 prev->next = cur->next;
        if (cur == tailNode) tailNode = prev;
        delete cur;
        --count;
    }

    // Find the tile in `lane` whose centre is closest to `hitY`, but only if
    // it is within `window` pixels of the hit line. Returns nullptr when the
    // player pressed the lane with no tile in range (a wrong press).  O(n)
    Node* findHittable(int lane, float hitY, float tileHeight, float window) {
        Node* best = nullptr;
        float bestDistance = window + 1.0f;
        for (Node* cur = headNode; cur != nullptr; cur = cur->next) {
            if (cur->tile.lane != lane) continue;
            float centre = cur->tile.y + tileHeight / 2.0f;
            float distance = centre > hitY ? centre - hitY : hitY - centre;
            if (distance <= window && distance < bestDistance) {
                best = cur;
                bestDistance = distance;
            }
        }
        return best;
    }

    // Remove every tile that has fallen completely past `limitY`.
    // Returns how many tiles were missed.                    O(n)
    int removeMissed(float limitY) {
        int missed = 0;
        Node* prev = nullptr;
        Node* cur = headNode;
        while (cur != nullptr) {
            if (cur->tile.y > limitY) {
                Node* old = cur;
                cur = cur->next;
                if (prev == nullptr) headNode = cur;
                else                 prev->next = cur;
                if (old == tailNode) tailNode = prev;
                delete old;
                --count;
                ++missed;
            } else {
                prev = cur;
                cur = cur->next;
            }
        }
        return missed;
    }

    void clear() {
        while (headNode != nullptr) {
            Node* old = headNode;
            headNode = headNode->next;
            delete old;
        }
        tailNode = nullptr;
        count = 0;
    }
};

// One entry of hit history, stored on the Stack so a hit can be undone.
struct HitRecord {
    int lane;
    int points;        // points this hit awarded
    int comboBefore;   // combo value before this hit (restored on undo)
};

// ----------------------------------------------------------------------------
//  HashMap  --  string -> int hash table with separate chaining
//  Average O(1) insert / search, O(n) worst case if many keys collide.
//  Used to store each player's best score by name.
// ----------------------------------------------------------------------------
class HashMap {
private:
    struct Entry {
        std::string key;
        int value;
        Entry* next;
        Entry(const std::string& k, int v) : key(k), value(v), next(nullptr) {}
    };

    Entry** table;                   // dynamically sized bucket array
    int bucketCount;                 // always a prime number
    std::size_t count;

    static bool isPrime(int n) {
        if (n < 2) return false;
        if (n % 2 == 0) return n == 2;
        for (int d = 3; d * d <= n; d += 2)
            if (n % d == 0) return false;
        return true;
    }
    static int nextPrime(int n) {
        if (n < 2) return 2;
        if (n % 2 == 0) ++n;
        while (!isPrime(n)) n += 2;
        return n;
    }

    // djb2 hash function: turns a name into a bucket index.
    int hash(const std::string& key) const {
        unsigned long h = 5381;
        for (char c : key) h = h * 33 + static_cast<unsigned char>(c);
        return static_cast<int>(h % static_cast<unsigned long>(bucketCount));
    }

    void allocateTable(int buckets) {
        bucketCount = nextPrime(buckets);
        table = new Entry*[bucketCount];
        for (int i = 0; i < bucketCount; ++i) table[i] = nullptr;
    }

    // Rehash when the load factor (count / bucketCount) would exceed 0.75.
    // Keeps average chain length below 1.5, so lookup stays O(1) average.
    // Amortized O(1) per insertion because the table doubles in size.
    void grow() {
        const int newBuckets = nextPrime(bucketCount * 2);
        Entry** oldTable = table;
        const int oldBucketCount = bucketCount;
        table = new Entry*[newBuckets];
        bucketCount = newBuckets;
        for (int i = 0; i < bucketCount; ++i) table[i] = nullptr;
        for (int i = 0; i < oldBucketCount; ++i) {
            Entry* cur = oldTable[i];
            while (cur != nullptr) {
                Entry* next = cur->next;
                int index = hash(cur->key);
                cur->next = table[index];
                table[index] = cur;
                cur = next;
            }
        }
        delete[] oldTable;
    }

public:
    HashMap() : table(nullptr), bucketCount(0), count(0) { allocateTable(53); }
    ~HashMap() {
        for (int i = 0; i < bucketCount; ++i) {
            Entry* cur = table[i];
            while (cur != nullptr) {
                Entry* old = cur;
                cur = cur->next;
                delete old;
            }
        }
        delete[] table;
    }
    HashMap(const HashMap&) = delete;
    HashMap& operator=(const HashMap&) = delete;

    std::size_t size() const { return count; }
    int buckets() const { return bucketCount; }

    // Insert a key, or update it if it already exists.       O(1) average
    void put(const std::string& key, int value) {
        if ((count + 1) * 4 > static_cast<std::size_t>(bucketCount) * 3) grow();
        int index = hash(key);
        for (Entry* cur = table[index]; cur != nullptr; cur = cur->next) {
            if (cur->key == key) { cur->value = value; return; }
        }
        Entry* entry = new Entry(key, value);
        entry->next = table[index];          // insert at head of chain
        table[index] = entry;
        ++count;
    }

    // Keep only the best (largest) score for a player.
    void putBest(const std::string& key, int value) {
        int existing = 0;
        if (!get(key, existing) || value > existing) put(key, value);
    }

    // Look a key up. Returns false when the key is absent.   O(1) average
    bool get(const std::string& key, int& valueOut) const {
        int index = hash(key);
        for (Entry* cur = table[index]; cur != nullptr; cur = cur->next) {
            if (cur->key == key) { valueOut = cur->value; return true; }
        }
        return false;
    }

    // All key/value pairs, in no particular order (the BST sorts them).
    std::vector<std::pair<std::string, int>> entries() const {
        std::vector<std::pair<std::string, int>> result;
        for (int i = 0; i < bucketCount; ++i)
            for (Entry* cur = table[i]; cur != nullptr; cur = cur->next)
                result.push_back({cur->key, cur->value});
        return result;
    }
};

// ----------------------------------------------------------------------------
//  ScoreBST  --  binary search tree keyed by score
//  Insert O(log n) average. An in-order traversal visits scores in sorted
//  order, so a reverse in-order traversal gives the leaderboard from the
//  highest score down -- sorting without a separate sort algorithm.
// ----------------------------------------------------------------------------
class ScoreBST {
private:
    struct Node {
        std::string name;
        int score;
        Node* left;
        Node* right;
        Node(const std::string& n, int s)
            : name(n), score(s), left(nullptr), right(nullptr) {}
    };
    Node* root;

    Node* insertRec(Node* node, const std::string& name, int score) {
        if (node == nullptr) return new Node(name, score);
        if (score < node->score)
            node->left = insertRec(node->left, name, score);
        else
            node->right = insertRec(node->right, name, score);  // equal -> right
        return node;
    }

    // Right subtree first = descending order (best score first).
    void descendingRec(Node* node,
                       std::vector<std::pair<std::string, int>>& out) const {
        if (node == nullptr) return;
        descendingRec(node->right, out);
        out.push_back({node->name, node->score});
        descendingRec(node->left, out);
    }

    void destroyRec(Node* node) {
        if (node == nullptr) return;
        destroyRec(node->left);
        destroyRec(node->right);
        delete node;
    }

public:
    ScoreBST() : root(nullptr) {}
    ~ScoreBST() { destroyRec(root); }
    ScoreBST(const ScoreBST&) = delete;
    ScoreBST& operator=(const ScoreBST&) = delete;

    void insert(const std::string& name, int score) {
        root = insertRec(root, name, score);
    }

    std::vector<std::pair<std::string, int>> leaderboard() const {
        std::vector<std::pair<std::string, int>> out;
        descendingRec(root, out);
        return out;
    }

    void clear() {
        destroyRec(root);
        root = nullptr;
    }
};

// ----------------------------------------------------------------------------
//  Graph  --  adjacency-list graph with BFS and DFS traversals (from scratch)
//
//  Used by the pattern scheduler: every vertex is one tile pattern and an
//  edge joins two patterns whose transition (last lane -> first lane) is a
//  comfortable one-hand move.  BFS picks the next pattern with the fewest
//  transitions from the current one, while DFS is used at start-up to prove
//  every pattern is reachable from pattern 0.
//
//  Memory: O(V + E).  BFS / DFS traversal: O(V + E) time, O(V) extra space.
// ----------------------------------------------------------------------------
class Graph {
public:
    struct Edge {
        int to;
        Edge* next;
        Edge(int t, Edge* n) : to(t), next(n) {}
    };

private:
    int vertexCount;
    Edge** heads;                 // array of adjacency-list heads

public:
    explicit Graph(int vertices) : vertexCount(vertices > 0 ? vertices : 0) {
        heads = new Edge*[vertexCount > 0 ? vertexCount : 1];
        for (int i = 0; i < vertexCount; ++i) heads[i] = nullptr;
    }
    ~Graph() {
        clear();
        delete[] heads;
    }
    Graph(const Graph&) = delete;
    Graph& operator=(const Graph&) = delete;

    int vertices() const { return vertexCount; }

    // Add a directed edge (u -> v) to the adjacency list.        O(1)
    void addDirectedEdge(int u, int v) {
        if (u < 0 || u >= vertexCount || v < 0 || v >= vertexCount || u == v) return;
        Edge* edge = new Edge(v, heads[u]);
        heads[u] = edge;
    }

    // Add an undirected edge (u -- v) to the adjacency lists.   O(1)
    void addEdge(int u, int v) {
        addDirectedEdge(u, v);
        addDirectedEdge(v, u);
    }

    // Breadth-first traversal order from `start`.               O(V + E)
    // Uses a plain int array as the queue (no std::queue).
    std::vector<int> bfsOrder(int start) const {
        std::vector<int> order;
        if (start < 0 || start >= vertexCount) return order;
        std::vector<char> visited(static_cast<std::size_t>(vertexCount), 0);
        std::vector<int> queue(static_cast<std::size_t>(vertexCount));
        int head = 0, tail = 0;
        visited[start] = 1;
        queue[tail++] = start;
        while (head < tail) {
            int u = queue[head++];
            order.push_back(u);
            for (Edge* e = heads[u]; e != nullptr; e = e->next) {
                if (!visited[e->to]) {
                    visited[e->to] = 1;
                    queue[tail++] = e->to;
                }
            }
        }
        return order;
    }

    // BFS shortest path (fewest edges) from `start` to `target`. O(V + E)
    // Returns an empty vector when `target` is unreachable.
    std::vector<int> shortestPath(int start, int target) const {
        std::vector<int> path;
        if (start < 0 || start >= vertexCount || target < 0 || target >= vertexCount)
            return path;
        std::vector<int> parent(static_cast<std::size_t>(vertexCount), -1);
        std::vector<int> queue(static_cast<std::size_t>(vertexCount));
        int head = 0, tail = 0;
        queue[tail++] = start;
        parent[start] = start;
        while (head < tail) {
            int u = queue[head++];
            if (u == target) break;
            for (Edge* e = heads[u]; e != nullptr; e = e->next) {
                if (parent[e->to] == -1) {
                    parent[e->to] = u;
                    queue[tail++] = e->to;
                }
            }
        }
        if (parent[target] == -1) return path;
        for (int v = target; v != start; v = parent[v]) path.push_back(v);
        path.push_back(start);
        for (std::size_t i = 0, j = path.size() - 1; i < j; ++i, --j) {
            int tmp = path[i]; path[i] = path[j]; path[j] = tmp;
        }
        return path;
    }

    // Depth-first traversal order from `start` (iterative, O(V + E)).
    std::vector<int> dfsOrder(int start) const {
        std::vector<int> order;
        if (start < 0 || start >= vertexCount) return order;
        std::vector<char> visited(static_cast<std::size_t>(vertexCount), 0);
        std::vector<int> stack;
        stack.push_back(start);
        visited[start] = 1;
        while (!stack.empty()) {
            int u = stack.back();
            stack.pop_back();
            order.push_back(u);
            for (Edge* e = heads[u]; e != nullptr; e = e->next) {
                if (!visited[e->to]) {
                    visited[e->to] = 1;
                    stack.push_back(e->to);
                }
            }
        }
        return order;
    }

    // Depth-first search path from `start` to `target` (iterative DFS tree
    // path -- valid, but not guaranteed to be the shortest one).  O(V + E)
    std::vector<int> dfsPath(int start, int target) const {
        std::vector<int> path;
        if (start < 0 || start >= vertexCount || target < 0 || target >= vertexCount)
            return path;
        std::vector<char> visited(static_cast<std::size_t>(vertexCount), 0);
        std::vector<int> parent(static_cast<std::size_t>(vertexCount), -1);
        std::vector<int> stack;
        stack.push_back(start);
        visited[start] = 1;
        while (!stack.empty()) {
            int u = stack.back();
            stack.pop_back();
            if (u == target) break;
            for (Edge* e = heads[u]; e != nullptr; e = e->next) {
                if (!visited[e->to]) {
                    visited[e->to] = 1;
                    parent[e->to] = u;
                    stack.push_back(e->to);
                }
            }
        }
        if (!visited[target]) return path;
        for (int v = target; v != -1; v = parent[v]) {
            path.push_back(v);
            if (v == start) break;
        }
        for (std::size_t i = 0, j = path.size() - 1; i < j; ++i, --j) {
            int tmp = path[i]; path[i] = path[j]; path[j] = tmp;
        }
        return path;
    }

    int reachableCount(int start) const {
        return static_cast<int>(bfsOrder(start).size());
    }

    void clear() {
        for (int i = 0; i < vertexCount; ++i) {
            Edge* cur = heads[i];
            while (cur != nullptr) {
                Edge* old = cur;
                cur = cur->next;
                delete old;
            }
            heads[i] = nullptr;
        }
    }
};

// ----------------------------------------------------------------------------
//  Leaderboard sorting algorithms (custom, no std::sort)
//  Scores are ordered best-first; equal scores are ordered by name so the
//  result is deterministic.
// ----------------------------------------------------------------------------
using ScoreEntry = std::pair<std::string, int>;

inline bool scoreComesFirst(const ScoreEntry& a, const ScoreEntry& b) {
    if (a.second != b.second) return a.second > b.second;
    return a.first < b.first;
}

// Insertion Sort -- O(n^2) time, O(1) extra space. Good for short lists.
inline void insertionSortLeaderboard(std::vector<ScoreEntry>& v) {
    for (std::size_t i = 1; i < v.size(); ++i) {
        ScoreEntry key = v[i];
        std::size_t j = i;
        while (j > 0 && scoreComesFirst(key, v[j - 1])) {
            v[j] = std::move(v[j - 1]);
            --j;
        }
        v[j] = std::move(key);
    }
}

inline void mergeRuns(std::vector<ScoreEntry>& v, std::vector<ScoreEntry>& tmp,
                      std::size_t left, std::size_t mid, std::size_t right) {
    std::size_t i = left, j = mid, k = left;
    while (i < mid && j < right) {
        if (scoreComesFirst(v[j], v[i])) tmp[k++] = std::move(v[j++]);
        else                            tmp[k++] = std::move(v[i++]);
    }
    while (i < mid)   tmp[k++] = std::move(v[i++]);
    while (j < right) tmp[k++] = std::move(v[j++]);
    for (std::size_t x = left; x < right; ++x) v[x] = std::move(tmp[x]);
}

inline void mergeSortRec(std::vector<ScoreEntry>& v, std::vector<ScoreEntry>& tmp,
                         std::size_t left, std::size_t right) {
    if (right - left <= 1) return;
    std::size_t mid = left + (right - left) / 2;
    mergeSortRec(v, tmp, left, mid);
    mergeSortRec(v, tmp, mid, right);
    mergeRuns(v, tmp, left, mid, right);
}

// Merge Sort -- O(n log n) time, O(n) extra space. Used for large leaderboards.
inline void mergeSortLeaderboard(std::vector<ScoreEntry>& v) {
    if (v.size() < 2) return;
    std::vector<ScoreEntry> tmp(v.size());
    mergeSortRec(v, tmp, 0, v.size());
}

#endif  // DATA_STRUCTURES_H
