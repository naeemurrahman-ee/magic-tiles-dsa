// Small self-checks for the hand-written data structures.
// Build & run (no SFML needed):
//   g++ -std=c++17 -I src tests/test_dsa.cpp -o test_dsa && ./test_dsa
#include <cassert>
#include <iostream>
#include <vector>

#include "DataStructures.h"

int main() {
    // Queue: first in, first out
    Queue<int> q;
    q.enqueue(0); q.enqueue(2); q.enqueue(3);
    assert(q.size() == 3);
    assert(q.dequeue() == 0);
    assert(q.dequeue() == 2);
    q.enqueue(1);
    assert(q.dequeue() == 3);
    assert(q.dequeue() == 1);
    assert(q.empty());

    // Stack: last in, first out
    Stack<HitRecord> s;
    s.push({1, 100, 0});
    s.push({2, 120, 1});
    assert(s.pop().points == 120);
    assert(s.pop().lane == 1);
    assert(s.empty());

    // TileList: add, find hittable, remove, count missed
    TileList tiles;
    tiles.add(0, 100.0f);
    tiles.add(2, 600.0f);   // centre 675, near hit line 680
    tiles.add(2, 900.0f);   // already past the bottom
    assert(tiles.size() == 3);
    TileList::Node* hit = tiles.findHittable(2, 680.0f, 150.0f, 115.0f);
    assert(hit != nullptr && hit->tile.y == 600.0f);
    assert(tiles.findHittable(1, 680.0f, 150.0f, 115.0f) == nullptr);
    tiles.removeNode(hit);
    assert(tiles.size() == 2);
    assert(tiles.removeMissed(800.0f) == 1);
    assert(tiles.size() == 1);

    // HashMap: insert, update, best-only, lookup
    HashMap scores;
    scores.put("Ali", 500);
    scores.put("Sara", 900);
    scores.putBest("Ali", 300);    // lower, ignored
    scores.putBest("Ali", 750);    // higher, kept
    int value = 0;
    assert(scores.get("Ali", value) && value == 750);
    assert(scores.get("Sara", value) && value == 900);
    assert(!scores.get("Nobody", value));
    assert(scores.size() == 2);

    // HashMap growth: many keys force rehashing; every key must survive
    HashMap bigMap;
    for (int i = 0; i < 1000; ++i) bigMap.put("User" + std::to_string(i), i * 3);
    assert(bigMap.size() == 1000);
    assert(bigMap.buckets() > 53);
    for (int i = 0; i < 1000; ++i) {
        int got = 0;
        assert(bigMap.get("User" + std::to_string(i), got) && got == i * 3);
    }
    assert(!bigMap.get("User1000", value));

    // ScoreBST: leaderboard comes out sorted, best first
    ScoreBST tree;
    for (const auto& e : scores.entries()) tree.insert(e.first, e.second);
    tree.insert("Bilal", 1200);
    auto board = tree.leaderboard();
    assert(board.size() == 3);
    assert(board[0].first == "Bilal" && board[0].second == 1200);
    assert(board[1].first == "Sara");
    assert(board[2].first == "Ali");

    // Graph: adjacency list, BFS shortest path, DFS traversal + path
    Graph g(6);
    g.addEdge(0, 1);
    g.addEdge(0, 2);
    g.addEdge(1, 3);
    g.addEdge(2, 3);
    g.addEdge(3, 4);
    g.addEdge(4, 5);
    auto bfs = g.bfsOrder(0);
    assert(bfs.size() == 6 && bfs[0] == 0);
    auto shortest = g.shortestPath(0, 5);          // 0-1-3-4-5 (4 edges)
    assert(shortest.size() == 5);
    assert(shortest.front() == 0 && shortest.back() == 5);
    auto dfs = g.dfsOrder(0);
    assert(dfs.size() == 6);
    auto dfsRoute = g.dfsPath(0, 5);
    assert(!dfsRoute.empty() && dfsRoute.front() == 0 && dfsRoute.back() == 5);
    assert(g.reachableCount(0) == 6);

    // Disconnected graph: unreachable target -> empty path, partial reach
    Graph disconnected(4);
    disconnected.addEdge(0, 1);
    assert(disconnected.reachableCount(0) == 2);
    assert(disconnected.shortestPath(0, 2).empty());
    assert(disconnected.dfsPath(0, 2).empty());
    assert(disconnected.dfsOrder(2).size() == 1);

    // Sorting algorithms: insertion sort == merge sort (deterministic order)
    std::vector<ScoreEntry> entries = {
        {"Ali", 500}, {"Sara", 900}, {"Bilal", 1200},
        {"Hina", 1200}, {"Usman", 100}, {"Zara", 700}};
    std::vector<ScoreEntry> byInsertion = entries;
    std::vector<ScoreEntry> byMerge = entries;
    insertionSortLeaderboard(byInsertion);
    mergeSortLeaderboard(byMerge);
    assert(byInsertion == byMerge);
    assert(byInsertion[0].first == "Bilal" && byInsertion[0].second == 1200);
    assert(byInsertion[1].first == "Hina" && byInsertion[1].second == 1200);
    for (std::size_t i = 1; i < byMerge.size(); ++i)
        assert(byMerge[i - 1].second >= byMerge[i].second);
    std::vector<ScoreEntry> empty1, empty2;
    insertionSortLeaderboard(empty1);
    mergeSortLeaderboard(empty2);
    assert(empty1.empty() && empty2.empty());

    std::cout << "All DSA tests passed.\n";
    return 0;
}
