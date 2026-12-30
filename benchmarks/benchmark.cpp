// ============================================================================
//  benchmark.cpp -- CEP empirical benchmarking for Magic Tiles (EE-203 / EE-203L)
//
//  Competing algorithms measured across input sizes from 100 to 50,000:
//    Experiment A -- Leaderboard ranking:
//        Insertion Sort O(n^2)  vs  Merge Sort O(n log n)  vs  ScoreBST O(n log n)
//    Experiment B -- Player-name lookup (1,000 queries):
//        Linear Search O(n)  vs  Binary Search O(log n)  vs  HashMap O(1) average
//    Experiment C -- Grid pathfinding (BFS vs DFS):
//        BFS shortest path (optimal)  vs  DFS tree path (non-optimal)
//    Experiment D -- Graph storage build cost (adjacency list, O(V + E))
//
//  Timing  : std::chrono::steady_clock, median of repeated trials.
//  Memory  : global operator new/delete counters record peak live heap bytes
//            allocated while an algorithm runs (excluding the input dataset).
//  Output  : <outdir>/benchmark_results.csv, <outdir>/simulated_players_50000.csv
// ============================================================================
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <new>
#include <random>
#include <string>
#include <vector>

#include "DataStructures.h"

// ----------------------------------------------------------------------------
//  Heap tracking: every global new/delete goes through a small header that
//  remembers the requested size, so both sized and unsized delete can update
//  the live/peak byte counters accurately.  A fixed open-addressed pointer
//  table (no heap of its own) recognises pointers allocated by this file, so
//  any allocation made inside a runtime DLL is left untouched instead of
//  being corrupted at shutdown.
// ----------------------------------------------------------------------------
namespace {
std::atomic<long long> g_liveBytes{0};
std::atomic<long long> g_peakBytes{0};

struct alignas(std::max_align_t) AllocHeader {
    std::size_t size;
};

constexpr std::size_t TABLE_SIZE = 1u << 20;   // 1,048,576 slots (8 MB BSS)
void* g_allocTable[TABLE_SIZE];                // zero-initialised
void* const TOMBSTONE = reinterpret_cast<void*>(static_cast<std::uintptr_t>(1));

std::size_t ptrHash(void* p) {
    std::uintptr_t x = reinterpret_cast<std::uintptr_t>(p);
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33;
    return static_cast<std::size_t>(x) & (TABLE_SIZE - 1);
}

void tableInsert(void* p) {
    std::size_t i = ptrHash(p);
    std::size_t firstTomb = TABLE_SIZE;
    for (std::size_t probes = 0; probes < TABLE_SIZE; ++probes) {
        void* slot = g_allocTable[i];
        if (slot == nullptr) {
            g_allocTable[firstTomb != TABLE_SIZE ? firstTomb : i] = p;
            return;
        }
        if (slot == TOMBSTONE && firstTomb == TABLE_SIZE) firstTomb = i;
        i = (i + 1) & (TABLE_SIZE - 1);
    }
}

bool tableErase(void* p) {
    std::size_t i = ptrHash(p);
    for (std::size_t probes = 0; probes < TABLE_SIZE; ++probes) {
        void* slot = g_allocTable[i];
        if (slot == nullptr) return false;
        if (slot == p) { g_allocTable[i] = TOMBSTONE; return true; }
        i = (i + 1) & (TABLE_SIZE - 1);
    }
    return false;
}

void* trackedAlloc(std::size_t size) {
    void* raw = std::malloc(size + sizeof(AllocHeader));
    if (!raw) throw std::bad_alloc();
    AllocHeader* header = static_cast<AllocHeader*>(raw);
    header->size = size;
    void* ptr = header + 1;
    tableInsert(ptr);
    const long long added = static_cast<long long>(size);
    const long long live = g_liveBytes.fetch_add(added) + added;
    long long peak = g_peakBytes.load();
    while (live > peak && !g_peakBytes.compare_exchange_weak(peak, live)) {}
    return ptr;
}

void trackedFree(void* ptr) noexcept {
    if (!ptr) return;
    if (!tableErase(ptr)) return;   // not allocated here -> leave it alone
    AllocHeader* header = static_cast<AllocHeader*>(ptr) - 1;
    g_liveBytes.fetch_sub(static_cast<long long>(header->size));
    std::free(header);
}
}  // namespace

void* operator new(std::size_t size) { return trackedAlloc(size); }
void* operator new[](std::size_t size) { return trackedAlloc(size); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    try { return trackedAlloc(size); } catch (...) { return nullptr; }
}
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    try { return trackedAlloc(size); } catch (...) { return nullptr; }
}
void operator delete(void* ptr) noexcept { trackedFree(ptr); }
void operator delete[](void* ptr) noexcept { trackedFree(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { trackedFree(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { trackedFree(ptr); }

namespace {

using Clock = std::chrono::steady_clock;

struct TrialResult {
    double ms = 0.0;
    double peakKB = 0.0;
};

template <typename F>
TrialResult measureOnce(F fn) {
    const long long before = g_liveBytes.load();
    g_peakBytes.store(before);
    const auto t0 = Clock::now();
    fn();
    const auto t1 = Clock::now();
    TrialResult result;
    result.ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    result.peakKB = static_cast<double>(g_peakBytes.load() - before) / 1024.0;
    if (result.peakKB < 0.0) result.peakKB = 0.0;
    return result;
}

TrialResult medianOf(std::vector<TrialResult> samples) {
    std::sort(samples.begin(), samples.end(),
              [](const TrialResult& a, const TrialResult& b) { return a.ms < b.ms; });
    return samples[samples.size() / 2];
}

volatile long long g_sink = 0;  // keeps algorithm outputs alive

std::vector<ScoreEntry> makePlayers(std::size_t n, unsigned seed = 42) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> scoreDist(1, 1000000);
    std::vector<ScoreEntry> players;
    players.reserve(n);
    for (std::size_t i = 0; i < n; ++i)
        players.push_back({"Player" + std::to_string(i + 1), scoreDist(rng)});
    return players;
}

bool isDescending(const std::vector<ScoreEntry>& v) {
    for (std::size_t i = 1; i < v.size(); ++i)
        if (v[i - 1].second < v[i].second) return false;
    return true;
}

void addGridEdges(Graph& g, int rows, int cols) {
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            int id = r * cols + c;
            if (c + 1 < cols) g.addEdge(id, id + 1);
            if (r + 1 < rows) g.addEdge(id, id + cols);
        }
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    std::cout << std::unitbuf;
    const std::string outDir = (argc >= 2) ? argv[1] : ".";
    std::error_code ec;
    std::filesystem::create_directories(outDir, ec);
    std::ofstream csv(outDir + "/benchmark_results.csv");
    if (!csv) {
        std::cerr << "Cannot write " << outDir << "/benchmark_results.csv\n";
        return 1;
    }
    csv << std::fixed << std::setprecision(4);
    csv << "experiment,algorithm,n,time_ms,memory_kb,path_length,metric,notes\n";

    auto writeRow = [&](const std::string& experiment, const std::string& algorithm,
                        long long n, double ms, double kb, long long pathLength,
                        const std::string& metric, const std::string& notes) {
        csv << experiment << ',' << algorithm << ',' << n << ',' << ms << ','
            << kb << ',' << pathLength << ',' << metric << ',' << notes << '\n';
        std::cout << std::left << std::setw(18) << experiment << std::setw(30)
                  << algorithm << std::setw(8) << n << std::right << std::setw(10)
                  << std::setprecision(4) << ms << " ms  " << std::setw(10)
                  << std::setprecision(3) << kb << " KB";
        if (pathLength >= 0) std::cout << "  path=" << pathLength;
        std::cout << '\n';
    };

    // Dataset file for the 50,000 simulated player records.
    const std::vector<std::size_t> sizes = {100, 500, 1000, 2500, 5000, 10000, 20000, 50000};
    {
        const std::vector<ScoreEntry> all = makePlayers(50000);
        std::ofstream dataset(outDir + "/simulated_players_50000.csv");
        dataset << "player_name,best_score\n";
        for (const auto& p : all) dataset << p.first << ',' << p.second << '\n';
    }

    // ========================================================================
    // Experiment A -- Leaderboard ranking
    // ========================================================================
    std::cout << "\n== Experiment A: Leaderboard ranking ==\n";
    for (std::size_t n : sizes) {
        const std::vector<ScoreEntry> base = makePlayers(n);

        // Insertion Sort O(n^2): fewer trials at large N because it is slow.
        {
            const int trials = n <= 2500 ? 5 : (n <= 10000 ? 3 : (n <= 20000 ? 2 : 1));
            std::vector<TrialResult> samples;
            for (int t = 0; t < trials; ++t) {
                std::vector<ScoreEntry> data = base;  // copy before timing
                TrialResult r = measureOnce([&]() { insertionSortLeaderboard(data); });
                if (!isDescending(data)) { std::cerr << "Insertion sort wrong!\n"; return 2; }
                g_sink += data.front().second;
                samples.push_back(r);
            }
            TrialResult r = medianOf(samples);
            writeRow("Leaderboard Sort", "Insertion Sort O(n^2)", static_cast<long long>(n),
                     r.ms, r.peakKB, -1, "sorted_ok=1",
                     "median of " + std::to_string(trials) + " trials");
        }

        // Merge Sort O(n log n)
        {
            const int trials = n <= 10000 ? 5 : 3;
            std::vector<TrialResult> samples;
            for (int t = 0; t < trials; ++t) {
                std::vector<ScoreEntry> data = base;
                TrialResult r = measureOnce([&]() { mergeSortLeaderboard(data); });
                if (!isDescending(data)) { std::cerr << "Merge sort wrong!\n"; return 2; }
                g_sink += data.front().second;
                samples.push_back(r);
            }
            TrialResult r = medianOf(samples);
            writeRow("Leaderboard Sort", "Merge Sort O(n log n)", static_cast<long long>(n),
                     r.ms, r.peakKB, -1, "sorted_ok=1",
                     "median of " + std::to_string(trials) + " trials");
        }

        // ScoreBST: build tree + reverse in-order traversal
        {
            const int trials = n <= 10000 ? 5 : 3;
            std::vector<TrialResult> samples;
            for (int t = 0; t < trials; ++t) {
                const std::vector<ScoreEntry> data = base;  // copy before timing
                TrialResult r = measureOnce([&]() {
                    ScoreBST tree;
                    for (const auto& e : data) tree.insert(e.first, e.second);
                    std::vector<ScoreEntry> board = tree.leaderboard();
                    if (!isDescending(board)) { std::cerr << "BST wrong!\n"; std::exit(2); }
                    g_sink += board.front().second;
                });
                samples.push_back(r);
            }
            TrialResult r = medianOf(samples);
            writeRow("Leaderboard Sort", "ScoreBST build + reverse inorder", static_cast<long long>(n),
                     r.ms, r.peakKB, -1, "sorted_ok=1",
                     "median of " + std::to_string(trials) + " trials");
        }
    }

    // ========================================================================
    // Experiment B -- Player-name lookup (Q = 1000 queries, 50% hits / 50% misses)
    // ========================================================================
    std::cout << "\n== Experiment B: Player lookup (1000 queries) ==\n";
    const int QUERIES = 1000;
    for (std::size_t n : sizes) {
        const std::vector<ScoreEntry> base = makePlayers(n);

        // Query list: half existing players, half absent names.
        std::vector<std::string> queries;
        queries.reserve(QUERIES);
        for (int q = 0; q < QUERIES; ++q) {
            if (q % 2 == 0) queries.push_back(base[(static_cast<std::size_t>(q) * 7919u) % n].first);
            else            queries.push_back("Ghost" + std::to_string(q));
        }
        const long long expectedFound = QUERIES / 2;

        // Linear Search O(n) over an unsorted array
        {
            const int trials = n <= 10000 ? 5 : 3;
            std::vector<TrialResult> samples;
            for (int t = 0; t < trials; ++t) {
                TrialResult r = measureOnce([&]() {
                    long long found = 0;
                    for (const std::string& key : queries) {
                        for (const auto& p : base) {
                            if (p.first == key) { ++found; break; }
                        }
                    }
                    g_sink += found;
                });
                samples.push_back(r);
            }
            TrialResult r = medianOf(samples);
            writeRow("Player Lookup", "Linear Search O(n)", static_cast<long long>(n),
                     r.ms, r.peakKB, -1, "found=" + std::to_string(expectedFound),
                     "1000 queries (500 hits / 500 misses)");
        }

        // Binary Search O(log n) over a name-sorted array (prepared before timing)
        {
            std::vector<ScoreEntry> sorted = base;
            std::sort(sorted.begin(), sorted.end(),
                      [](const ScoreEntry& a, const ScoreEntry& b) { return a.first < b.first; });
            const int trials = n <= 10000 ? 5 : 3;
            std::vector<TrialResult> samples;
            for (int t = 0; t < trials; ++t) {
                TrialResult r = measureOnce([&]() {
                    long long found = 0;
                    for (const std::string& key : queries) {
                        std::size_t lo = 0, hi = sorted.size();
                        while (lo < hi) {
                            std::size_t mid = lo + (hi - lo) / 2;
                            if (sorted[mid].first < key) lo = mid + 1;
                            else                         hi = mid;
                        }
                        if (lo < sorted.size() && sorted[lo].first == key) ++found;
                    }
                    g_sink += found;
                });
                samples.push_back(r);
            }
            TrialResult r = medianOf(samples);
            writeRow("Player Lookup", "Binary Search O(log n)", static_cast<long long>(n),
                     r.ms, r.peakKB, -1, "found=" + std::to_string(expectedFound),
                     "1000 queries; sorted array prepared before timing");
        }

        // HashMap build cost + memory (table itself, O(n) storage)
        {
            const int trials = n <= 10000 ? 5 : 3;
            std::vector<TrialResult> samples;
            for (int t = 0; t < trials; ++t) {
                TrialResult r = measureOnce([&]() {
                    HashMap map;
                    for (const auto& p : base) map.put(p.first, p.second);
                    g_sink += static_cast<long long>(map.size());
                });
                samples.push_back(r);
            }
            TrialResult r = medianOf(samples);
            writeRow("Hash Table Build", "HashMap put O(n) total", static_cast<long long>(n),
                     r.ms, r.peakKB, -1, "entries=" + std::to_string(n),
                     "djb2, separate chaining, dynamic rehash at load 0.75");
        }

        // HashMap O(1) average lookup (hash table built before timing)
        {
            HashMap map;
            for (const auto& p : base) map.put(p.first, p.second);
            const int trials = n <= 10000 ? 5 : 3;
            std::vector<TrialResult> samples;
            for (int t = 0; t < trials; ++t) {
                TrialResult r = measureOnce([&]() {
                    long long found = 0;
                    int value = 0;
                    for (const std::string& key : queries) {
                        if (map.get(key, value)) { ++found; g_sink += value; }
                    }
                    g_sink += found;
                });
                samples.push_back(r);
            }
            TrialResult r = medianOf(samples);
            writeRow("Player Lookup", "HashMap O(1) average", static_cast<long long>(n),
                     r.ms, r.peakKB, -1, "found=" + std::to_string(expectedFound),
                     "1000 queries; separate chaining, load factor <= 0.75");
        }
    }

    // ========================================================================
    // Experiment C/D -- Grid graph: adjacency-list build + BFS vs DFS path
    // ========================================================================
    std::cout << "\n== Experiment C: Grid pathfinding BFS vs DFS ==\n";
    struct GridSpec { int rows; int cols; };
    const std::vector<GridSpec> grids = {
        {10, 10}, {20, 25}, {25, 40}, {50, 50}, {50, 100},
        {100, 100}, {100, 200}, {200, 250}};   // 100 .. 50,000 vertices

    for (const GridSpec& gs : grids) {
        const int rows = gs.rows, cols = gs.cols;
        const long long nodes = static_cast<long long>(rows) * cols;

        // Graph build cost: measure constructing the full adjacency list.
        {
            const int trials = 5;
            std::vector<TrialResult> samples;
            for (int t = 0; t < trials; ++t) {
                TrialResult r = measureOnce([&]() {
                    Graph g(rows * cols);
                    addGridEdges(g, rows, cols);
                    g_sink += g.reachableCount(0);
                });
                samples.push_back(r);
            }
            TrialResult r = medianOf(samples);
            writeRow("Graph Build", "Adjacency List O(V+E)", nodes, r.ms, r.peakKB, -1,
                     "vertices=" + std::to_string(nodes),
                     std::to_string(rows) + "x" + std::to_string(cols) + " grid");
        }

        Graph grid(rows * cols);
        addGridEdges(grid, rows, cols);

        // BFS shortest path
        {
            const int trials = nodes <= 10000 ? 5 : 3;
            std::vector<TrialResult> samples;
            long long pathLength = 0;
            for (int t = 0; t < trials; ++t) {
                TrialResult r = measureOnce([&]() {
                    std::vector<int> path = grid.shortestPath(0, rows * cols - 1);
                    pathLength = static_cast<long long>(path.size());
                    g_sink += pathLength;
                });
                samples.push_back(r);
            }
            TrialResult r = medianOf(samples);
            writeRow("Grid Pathfinding", "BFS shortest path", nodes, r.ms, r.peakKB,
                     pathLength, "optimal=1",
                     std::to_string(rows) + "x" + std::to_string(cols) + " grid, (0,0)->(" +
                     std::to_string(rows - 1) + "," + std::to_string(cols - 1) + ")");
        }

        // DFS tree path
        {
            const int trials = nodes <= 10000 ? 5 : 3;
            std::vector<TrialResult> samples;
            long long pathLength = 0;
            for (int t = 0; t < trials; ++t) {
                TrialResult r = measureOnce([&]() {
                    std::vector<int> path = grid.dfsPath(0, rows * cols - 1);
                    pathLength = static_cast<long long>(path.size());
                    g_sink += pathLength;
                });
                samples.push_back(r);
            }
            TrialResult r = medianOf(samples);
            writeRow("Grid Pathfinding", "DFS tree path", nodes, r.ms, r.peakKB,
                     pathLength, "optimal=0",
                     std::to_string(rows) + "x" + std::to_string(cols) + " grid, iterative DFS");
        }
    }

    csv.close();
    std::cout << "\nSink (prevents dead-code elimination): " << g_sink << '\n';
    std::cout << "Wrote " << outDir << "/benchmark_results.csv\n";
    return 0;
}
