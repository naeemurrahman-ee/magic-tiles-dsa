// ============================================================================
//  Magic Tiles -- DSA Lab Project (C++17 + SFML 2.6)
//
//  Black tiles fall down four lanes. Press D / F / J / K (or click a lane)
//  exactly when a tile crosses the hit line. Three misses end the game, and
//  the tiles fall faster the more you hit.
//
//  Data structures (all hand-written in DataStructures.h):
//    Queue<int>       upcoming tile lanes waiting to spawn        (FIFO)
//    TileList         tiles currently on screen                   (linked list)
//    Stack<HitRecord> hit history, powers the Undo key (U)        (LIFO)
//    HashMap          player name -> best score                   (hash table)
//    ScoreBST         leaderboard, sorted by in-order traversal   (BST)
//    Arrays           lanes, keys, colours and tile patterns
// ============================================================================
#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "DataStructures.h"

namespace {

// ---- Window / board geometry -------------------------------------------------
constexpr unsigned WIN_W = 480;
constexpr unsigned WIN_H = 800;
constexpr int LANES = 4;
constexpr float LANE_W = WIN_W / static_cast<float>(LANES);  // 120 px
constexpr float HUD_H = 70.0f;          // top score bar
constexpr float TILE_H = 150.0f;
constexpr float HIT_Y = 680.0f;         // centre of the hit line
constexpr float HIT_WINDOW = 115.0f;    // how far from the line a press counts
constexpr float START_SPEED = 260.0f;   // pixels per second
constexpr float MAX_SPEED = 680.0f;

const char* LANE_KEYS = "DFJK";
const sf::Color LANE_COLOURS[LANES] = {
    sf::Color(52, 152, 219),   // blue
    sf::Color(46, 204, 113),   // green
    sf::Color(241, 196, 15),   // yellow
    sf::Color(231, 76, 60),    // red
};

// Ready-made tile patterns (lane numbers). Patterns are enqueued into the
// Queue, so tiles always spawn in a musical, playable order instead of
// being purely random.
const std::vector<std::vector<int>> PATTERNS = {
    {0, 1, 2, 3, 2, 1, 0, 1},
    {1, 1, 2, 2, 3, 3, 2, 1},
    {0, 2, 1, 3, 0, 2, 1, 3},
    {3, 2, 1, 0, 1, 2, 3, 2},
    {0, 0, 1, 2, 3, 3, 2, 1},
    {1, 3, 2, 0, 2, 3, 1, 0},
    {2, 1, 0, 1, 2, 2, 3, 2},
    {0, 3, 1, 2, 0, 3, 1, 2},
};

enum class State { Menu, Playing, Paused, GameOver };

struct Particle {
    sf::Vector2f pos;
    sf::Vector2f vel;
    float life;  // seconds remaining
    sf::Color colour;
};

// Generates a short piano-like tone in memory, so the game needs no
// sound files. Each lane plays a different note of a pentatonic scale.
class TonePlayer {
public:
    TonePlayer() {
        const double notes[LANES] = {523.25, 587.33, 659.25, 783.99};  // C5 D5 E5 G5
        for (int i = 0; i < LANES; ++i) {
            buffers[i] = makeTone(notes[i], 0.35);
            sounds[i].setBuffer(buffers[i]);
        }
        buzzBuffer = makeTone(140.0, 0.25);
        buzz.setBuffer(buzzBuffer);
    }
    void playLane(int lane) { if (!muted) sounds[lane].play(); }
    void playBuzz()         { if (!muted) buzz.play(); }
    void toggleMute()       { muted = !muted; }
    bool isMuted() const    { return muted; }

private:
    static sf::SoundBuffer makeTone(double frequency, double seconds) {
        const unsigned sampleRate = 44100;
        const std::size_t count = static_cast<std::size_t>(sampleRate * seconds);
        std::vector<sf::Int16> samples(count);
        for (std::size_t i = 0; i < count; ++i) {
            double t = static_cast<double>(i) / sampleRate;
            double decay = std::exp(-3.0 * t / seconds);
            double wave = std::sin(2 * 3.14159265 * frequency * t)
                        + 0.4 * std::sin(2 * 3.14159265 * frequency * 2 * t);
            samples[i] = static_cast<sf::Int16>(9000 * decay * wave);
        }
        sf::SoundBuffer buffer;
        buffer.loadFromSamples(samples.data(), count, 1, sampleRate);
        return buffer;
    }
    sf::SoundBuffer buffers[LANES];
    sf::Sound sounds[LANES];
    sf::SoundBuffer buzzBuffer;
    sf::Sound buzz;
    bool muted = false;
};

bool loadFont(sf::Font& font) {
    const char* paths[] = {
        "assets/DejaVuSans-Bold.ttf",
        "../assets/DejaVuSans-Bold.ttf",
        "../../assets/DejaVuSans-Bold.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
    };
    for (const char* path : paths)
        if (font.loadFromFile(path)) return true;
    return false;
}

}  // namespace

class Game {
public:
    Game()
        : window(sf::VideoMode(WIN_W, WIN_H), "Magic Tiles - DSA Project",
                 sf::Style::Titlebar | sf::Style::Close),
          rng(static_cast<unsigned>(
              std::chrono::steady_clock::now().time_since_epoch().count())),
          patternGraph(static_cast<int>(PATTERNS.size())) {
        window.setFramerateLimit(60);
        if (!loadFont(font))
            std::cerr << "Warning: no font found, text will not be drawn.\n";
        buildPatternGraph();
        loadLeaderboard();
    }

    void run() {
        sf::Clock clock;
        while (window.isOpen()) {
            float dt = std::min(clock.restart().asSeconds(), 0.05f);
            handleEvents();
            if (state == State::Playing) update(dt);
            updateEffects(dt);
            draw();
        }
    }

    // Automated scripted playtest (run with: MagicTiles.exe --playtest <dir>).
    // Drives the real game logic -- update(), pressLane(), undoLastHit(),
    // pause and game over -- instead of faking the screen, and saves a
    // screenshot of each state. Returns non-zero if any check fails.
    int runPlaytest(const std::string& outDir) {
        std::error_code ec;
        std::filesystem::create_directories(outDir, ec);
        int failures = 0;

        auto capture = [&](const std::string& fileName) {
            // Render the exact same frame off-screen so the PNG is pixel-perfect
            // (reading back the on-screen window can lag by one frame).
            sf::RenderTexture offscreen;
            if (!offscreen.create(WIN_W, WIN_H)) {
                std::cerr << "FAILED to create render texture\n";
                ++failures;
                return;
            }
            drawTo(offscreen);
            offscreen.display();
            const std::string path = outDir + "/" + fileName;
            if (!offscreen.getTexture().copyToImage().saveToFile(path)) {
                std::cerr << "FAILED to save " << path << "\n";
                ++failures;
            } else {
                std::cout << "screenshot: " << path << "\n";
            }
            draw();  // keep the visible window in sync with the captured frame
        };

        const float dt = 1.0f / 120.0f;
        int simSteps = 0;
        auto step = [&]() { update(dt); updateEffects(dt); ++simSteps; };
        auto autoplayStep = [&]() {
            // Press the lane whose tile is within 6 px of the hit line.
            for (int lane = 0; lane < LANES; ++lane) {
                if (tiles.findHittable(lane, HIT_Y, TILE_H, 6.0f) != nullptr) {
                    pressLane(lane);
                    return true;
                }
            }
            return false;
        };

        // 1. Menu (typed player name, best score looked up in the HashMap).
        playerName = "Naeem";
        state = State::Menu;
        capture("01_menu.png");

        // 2. Start the game and auto-play four PERFECT hits.
        startGame();
        int guard = 0;
        while (state == State::Playing && hits < 4 && guard++ < 120 * 30) {
            step();
            autoplayStep();
        }
        updateEffects(0.08f);  // keep judgement text + particles visible
        capture("02_gameplay.png");

        // 3. Play to 10 hits, then undo the last hit using the Stack.
        guard = 0;
        while (state == State::Playing && hits < 10 && guard++ < 120 * 30) {
            step();
            autoplayStep();
        }
        const int scoreBeforeUndo = score;
        undoLastHit();
        updateEffects(0.08f);
        capture("03_undo.png");
        const bool undoOk = (score < scoreBeforeUndo && tiles.size() > 0);

        // Re-hit the restored tile to keep the streak going, then pause.
        guard = 0;
        while (state == State::Playing && hits < 10 && guard++ < 120 * 5) {
            step();
            autoplayStep();
        }
        if (state == State::Playing) handleKey(sf::Keyboard::P);
        capture("04_paused.png");
        const bool pausedOk = (state == State::Paused);
        if (state == State::Paused) handleKey(sf::Keyboard::P);  // resume

        // 4. Continue to a longer combo and capture gameplay again.
        guard = 0;
        while (state == State::Playing && hits < 22 && guard++ < 120 * 60) {
            step();
            autoplayStep();
        }
        updateEffects(0.06f);
        capture("05_gameplay_combo.png");

        // 5. Stop playing: let tiles fall past the bottom until Game Over.
        guard = 0;
        while (state == State::Playing && guard++ < 120 * 60) step();
        updateEffects(0.10f);
        capture("06_gameover.png");

        int best = 0;
        const bool stored = bestScores.get(playerName, best) && best == score;
        bool listed = false, inTopFive = false;
        for (std::size_t i = 0; i < leaderboard.size(); ++i) {
            if (leaderboard[i].first == playerName && leaderboard[i].second == score) {
                listed = true;
                if (i < 5) inTopFive = true;
            }
        }

        std::cout << "Playtest summary: hits=" << hits << " misses=" << misses
                  << " wrongPresses=" << wrongPresses << " score=" << score
                  << " maxCombo=" << maxCombo << " simTime="
                  << (simSteps * dt) << "s\n";
        if (!undoOk)      { std::cerr << "FAIL: undo check\n"; ++failures; }
        if (!pausedOk)    { std::cerr << "FAIL: pause check\n"; ++failures; }
        if (state != State::GameOver) { std::cerr << "FAIL: game over not reached\n"; ++failures; }
        if (!stored)      { std::cerr << "FAIL: best score not stored in HashMap\n"; ++failures; }
        if (!listed || !inTopFive) { std::cerr << "FAIL: leaderboard entry missing\n"; ++failures; }
        if (hits < 22)    { std::cerr << "FAIL: expected 22 hits\n"; ++failures; }
        std::cout << (failures == 0 ? "Playtest PASSED\n" : "Playtest FAILED\n");
        return failures == 0 ? 0 : 1;
    }

private:
    // ---- game state ---------------------------------------------------------
    sf::RenderWindow window;
    sf::RenderTarget* activeTarget = nullptr;  // window, or off-screen for screenshots
    sf::Font font;
    TonePlayer tones;
    std::mt19937 rng;
    State state = State::Menu;

    Queue<int> spawnQueue;          // DSA: FIFO queue of upcoming lanes
    TileList tiles;                 // DSA: linked list of falling tiles
    Stack<HitRecord> hitHistory;    // DSA: LIFO stack for undo
    HashMap bestScores;             // DSA: hash map name -> best score
    ScoreBST leaderboardTree;       // DSA: BST that sorts the leaderboard
    Graph patternGraph;             // DSA: adjacency-list graph of patterns
    int lastPattern = -1;           // pattern index last pushed into the queue
    std::vector<std::pair<std::string, int>> leaderboard;

    std::string playerName = "Player";
    int score = 0, combo = 0, maxCombo = 0, lives = 3;
    int hits = 0, misses = 0, wrongPresses = 0;
    float speed = START_SPEED;
    float spawnTimer = 0.0f;

    float flashTimer[LANES] = {0, 0, 0, 0};
    bool flashGood[LANES] = {true, true, true, true};
    std::string judgement;
    sf::Color judgementColour = sf::Color::White;
    float judgementTimer = 0.0f;
    std::vector<Particle> particles;

    // ---- setup / reset --------------------------------------------------------
    // Build the pattern-transition graph: a directed edge i -> j exists when
    // moving from the last lane of pattern i to the first lane of pattern j
    // is a comfortable step (at most one lane away).
    void buildPatternGraph() {
        const int n = static_cast<int>(PATTERNS.size());
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                if (i == j) continue;
                int step = std::abs(PATTERNS[i].back() - PATTERNS[j].front());
                if (step <= 1) patternGraph.addDirectedEdge(i, j);
            }
        }
        // DFS connectivity check: every pattern must be reachable from 0.
        std::vector<int> dfs = patternGraph.dfsOrder(0);
        std::cout << "Pattern graph: " << n << " vertices, " << dfs.size()
                  << " visited by DFS, " << patternGraph.reachableCount(0)
                  << " reachable by BFS\n";
    }

    void refillQueue() {
        const int n = static_cast<int>(PATTERNS.size());
        while (spawnQueue.size() < 24) {
            if (lastPattern < 0) {
                lastPattern = static_cast<int>(rng() % static_cast<unsigned>(n));
            } else {
                // BFS from the previous pattern: the first layers of the BFS
                // order are the patterns that need the fewest transitions.
                // Pick among the nearest three for variety, never repeating
                // the same pattern twice in a row.
                std::vector<int> bfs = patternGraph.bfsOrder(lastPattern);
                if (bfs.size() > 1) {
                    std::size_t span = std::min<std::size_t>(3, bfs.size() - 1);
                    std::size_t pick = 1 + (rng() % span);
                    lastPattern = bfs[pick];
                } else {
                    lastPattern = static_cast<int>(rng() % static_cast<unsigned>(n));
                }
            }
            for (int lane : PATTERNS[lastPattern]) spawnQueue.enqueue(lane);
        }
    }

    void startGame() {
        if (playerName.empty()) playerName = "Player";
        tiles.clear();
        spawnQueue.clear();
        hitHistory.clear();
        particles.clear();
        lastPattern = -1;
        refillQueue();
        score = combo = maxCombo = hits = misses = wrongPresses = 0;
        lives = 3;
        speed = START_SPEED;
        spawnTimer = 0.0f;
        judgement.clear();
        state = State::Playing;
    }

    void gameOver() {
        state = State::GameOver;
        bestScores.putBest(playerName, score);   // hash map keeps the best
        saveLeaderboard();
        rebuildLeaderboard();
    }

    void rebuildLeaderboard() {
        std::vector<std::pair<std::string, int>> entries = bestScores.entries();

        // ScoreBST: insert every (name, score) pair, then reverse in-order.
        leaderboardTree.clear();
        for (const auto& entry : entries)
            leaderboardTree.insert(entry.first, entry.second);
        leaderboard = leaderboardTree.leaderboard();  // BST in-order = sorted

        // Sorting cross-check: adaptive Insertion Sort (short lists) or
        // Merge Sort (long lists), both custom-written in DataStructures.h.
        std::vector<std::pair<std::string, int>> sorted = entries;
        if (sorted.size() <= 16) insertionSortLeaderboard(sorted);
        else                     mergeSortLeaderboard(sorted);

        bool agree = sorted.size() == leaderboard.size();
        for (std::size_t i = 0; agree && i < sorted.size(); ++i)
            agree = sorted[i].second == leaderboard[i].second;
        if (!agree) leaderboard = sorted;   // safety fallback
    }

    // ---- leaderboard file (name score, one per line) --------------------------
    void loadLeaderboard() {
        std::ifstream in("leaderboard.txt");
        std::string name;
        int value;
        while (in >> name >> value) bestScores.putBest(name, value);
        rebuildLeaderboard();
    }

    void saveLeaderboard() {
        std::ofstream out("leaderboard.txt");
        for (const auto& entry : bestScores.entries())
            out << entry.first << ' ' << entry.second << '\n';
    }

    // ---- input ----------------------------------------------------------------
    void handleEvents() {
        sf::Event event;
        while (window.pollEvent(event)) {
            if (event.type == sf::Event::Closed) window.close();

            if (event.type == sf::Event::TextEntered && state == State::Menu) {
                char c = static_cast<char>(event.text.unicode);
                if (c == '\b') {
                    if (!playerName.empty()) playerName.pop_back();
                } else if (std::isalnum(static_cast<unsigned char>(c)) &&
                           playerName.size() < 12) {
                    playerName += c;
                }
            }

            if (event.type == sf::Event::MouseButtonPressed &&
                event.mouseButton.button == sf::Mouse::Left) {
                int lane = static_cast<int>(event.mouseButton.x / LANE_W);
                if (state == State::Playing && lane >= 0 && lane < LANES)
                    pressLane(lane);
                else if (state == State::Menu)
                    startGame();
            }

            if (event.type == sf::Event::KeyPressed) handleKey(event.key.code);
        }
    }

    void handleKey(sf::Keyboard::Key key) {
        using K = sf::Keyboard;
        if (key == K::M) { tones.toggleMute(); return; }

        switch (state) {
            case State::Menu:
                if (key == K::Enter || key == K::Space) startGame();
                if (key == K::Escape) window.close();
                break;
            case State::Playing: {
                const sf::Keyboard::Key laneKeys[LANES] = {K::D, K::F, K::J, K::K};
                const sf::Keyboard::Key numKeys[LANES]  = {K::Num1, K::Num2, K::Num3, K::Num4};
                for (int i = 0; i < LANES; ++i)
                    if (key == laneKeys[i] || key == numKeys[i]) pressLane(i);
                if (key == K::U) undoLastHit();
                if (key == K::P || key == K::Escape) state = State::Paused;
                break;
            }
            case State::Paused:
                if (key == K::P || key == K::Enter) state = State::Playing;
                if (key == K::R) startGame();
                if (key == K::Escape) state = State::Menu;
                break;
            case State::GameOver:
                if (key == K::R || key == K::Enter) startGame();
                if (key == K::Escape) state = State::Menu;
                break;
        }
    }

    // The core gameplay action: the player pressed a lane.
    void pressLane(int lane) {
        TileList::Node* node = tiles.findHittable(lane, HIT_Y, TILE_H, HIT_WINDOW);
        flashTimer[lane] = 0.18f;

        if (node == nullptr) {           // pressed with no tile in range
            flashGood[lane] = false;
            combo = 0;
            ++wrongPresses;
            --lives;
            showJudgement("WRONG!", sf::Color(231, 76, 60));
            tones.playBuzz();
            if (lives <= 0) gameOver();
            return;
        }

        float centre = node->tile.y + TILE_H / 2.0f;
        float distance = std::fabs(centre - HIT_Y);
        std::string label;
        int points;
        sf::Color colour;
        if (distance <= 28)      { label = "PERFECT"; points = 100; colour = sf::Color(46, 204, 113); }
        else if (distance <= 65) { label = "GREAT";   points = 70;  colour = sf::Color(52, 152, 219); }
        else                     { label = "GOOD";    points = 40;  colour = sf::Color(241, 196, 15); }

        int comboBonus = std::min(combo, 50);   // reward long combos
        int total = points + comboBonus;

        // Push the hit on the stack BEFORE changing score/combo, so Undo
        // can restore the exact previous state.
        hitHistory.push({lane, total, combo});
        tiles.removeNode(node);

        score += total;
        ++combo;
        maxCombo = std::max(maxCombo, combo);
        ++hits;
        speed = std::min(MAX_SPEED, START_SPEED + hits * 7.0f);

        flashGood[lane] = true;
        showJudgement(label, colour);
        spawnParticles(lane, LANE_COLOURS[lane]);
        tones.playLane(lane);
    }

    // DSA demo: pop the stack to undo the most recent hit.
    void undoLastHit() {
        if (hitHistory.empty()) return;
        HitRecord last = hitHistory.pop();
        score = std::max(0, score - last.points);
        combo = last.comboBefore;
        hits = std::max(0, hits - 1);
        tiles.add(last.lane, HIT_Y - TILE_H / 2.0f);  // tile comes back
        showJudgement("UNDO", sf::Color(155, 89, 182));
    }

    void showJudgement(const std::string& text, sf::Color colour) {
        judgement = text;
        judgementColour = colour;
        judgementTimer = 0.55f;
    }

    void spawnParticles(int lane, sf::Color colour) {
        std::uniform_real_distribution<float> vx(-140.0f, 140.0f);
        std::uniform_real_distribution<float> vy(-260.0f, -60.0f);
        for (int i = 0; i < 14; ++i) {
            particles.push_back({{lane * LANE_W + LANE_W / 2, HIT_Y},
                                 {vx(rng), vy(rng)}, 0.5f, colour});
        }
    }

    // ---- per-frame update -------------------------------------------------------
    void update(float dt) {
        // Spawn tiles from the front of the queue at a steady spacing.
        spawnTimer -= dt;
        float spawnInterval = (TILE_H + 45.0f) / speed;
        if (spawnTimer <= 0.0f) {
            refillQueue();
            int lane = spawnQueue.dequeue();          // FIFO: oldest first
            tiles.add(lane, HUD_H - TILE_H);          // enter from the top
            spawnTimer = spawnInterval;
        }

        // Walk the linked list once: move every tile down.
        for (TileList::Node* n = tiles.head(); n != nullptr; n = n->next)
            n->tile.y += speed * dt;

        // Tiles that fell past the bottom were missed.
        int missedNow = tiles.removeMissed(static_cast<float>(WIN_H));
        if (missedNow > 0) {
            misses += missedNow;
            lives -= missedNow;
            combo = 0;
            showJudgement("MISS!", sf::Color(231, 76, 60));
            tones.playBuzz();
            if (lives <= 0) gameOver();
        }
    }

    void updateEffects(float dt) {
        for (int i = 0; i < LANES; ++i)
            flashTimer[i] = std::max(0.0f, flashTimer[i] - dt);
        judgementTimer = std::max(0.0f, judgementTimer - dt);
        for (auto& p : particles) {
            p.pos += p.vel * dt;
            p.vel.y += 700.0f * dt;      // gravity
            p.life -= dt;
        }
        particles.erase(std::remove_if(particles.begin(), particles.end(),
                                       [](const Particle& p) { return p.life <= 0; }),
                        particles.end());
    }

    // ---- drawing ------------------------------------------------------------------
    void drawText(const std::string& str, unsigned size, sf::Color colour,
                  float x, float y, bool centre = false) {
        sf::Text text;
        text.setString(sf::String::fromUtf8(str.begin(), str.end()));
        text.setFont(font);
        text.setCharacterSize(size);
        text.setFillColor(colour);
        if (centre) {
            sf::FloatRect b = text.getLocalBounds();
            text.setOrigin(b.left + b.width / 2, b.top + b.height / 2);
        }
        text.setPosition(x, y);
        activeTarget->draw(text);
    }

    // Draw the whole frame into any render target (the window normally, or
    // an off-screen RenderTexture when the playtest saves a screenshot).
    void drawTo(sf::RenderTarget& target) {
        activeTarget = &target;
        target.clear(sf::Color(245, 245, 245));
        drawBoard();
        drawTiles();
        drawParticles();
        drawHud();
        if (state == State::Menu) drawMenu();
        if (state == State::Paused) drawOverlay("PAUSED", "P  resume      R  restart      Esc  menu");
        if (state == State::GameOver) drawGameOver();
    }

    void draw() {
        drawTo(window);
        window.display();
    }

    void drawBoard() {
        for (int i = 0; i < LANES; ++i) {
            sf::RectangleShape lane({LANE_W, static_cast<float>(WIN_H)});
            lane.setPosition(i * LANE_W, 0);
            lane.setFillColor(i % 2 == 0 ? sf::Color(250, 250, 250)
                                         : sf::Color(235, 235, 238));
            activeTarget->draw(lane);

            if (flashTimer[i] > 0) {     // lane flash on press
                sf::RectangleShape flash({LANE_W, static_cast<float>(WIN_H)});
                flash.setPosition(i * LANE_W, 0);
                sf::Color c = flashGood[i] ? sf::Color(46, 204, 113, 70)
                                           : sf::Color(231, 76, 60, 90);
                flash.setFillColor(c);
                activeTarget->draw(flash);
            }

            // Key label in a circle at the bottom of the lane.
            sf::CircleShape circle(26);
            circle.setOrigin(26, 26);
            circle.setPosition(i * LANE_W + LANE_W / 2, WIN_H - 42);
            circle.setFillColor(sf::Color::White);
            circle.setOutlineColor(LANE_COLOURS[i]);
            circle.setOutlineThickness(3);
            activeTarget->draw(circle);
            drawText(std::string(1, LANE_KEYS[i]), 24, sf::Color(40, 40, 40),
                     i * LANE_W + LANE_W / 2, WIN_H - 42, true);
        }
        // Hit line
        sf::RectangleShape line({static_cast<float>(WIN_W), 4});
        line.setPosition(0, HIT_Y - 2);
        line.setFillColor(sf::Color(52, 152, 219));
        activeTarget->draw(line);
    }

    void drawTiles() {
        for (TileList::Node* n = tiles.head(); n != nullptr; n = n->next) {
            float x = n->tile.lane * LANE_W;
            sf::RectangleShape tile({LANE_W - 6, TILE_H});
            tile.setPosition(x + 3, n->tile.y);
            tile.setFillColor(sf::Color(18, 18, 22));       // classic black tile
            activeTarget->draw(tile);
            sf::RectangleShape strip({LANE_W - 6, 8});      // coloured top edge
            strip.setPosition(x + 3, n->tile.y);
            strip.setFillColor(LANE_COLOURS[n->tile.lane]);
            activeTarget->draw(strip);
            drawText("\xE2\x99\xAA", 44, sf::Color(255, 255, 255),   // music note
                     x + LANE_W / 2, n->tile.y + TILE_H / 2, true);
        }
    }

    void drawParticles() {
        for (const auto& p : particles) {
            sf::CircleShape dot(4);
            dot.setOrigin(4, 4);
            dot.setPosition(p.pos);
            sf::Color c = p.colour;
            c.a = static_cast<sf::Uint8>(255 * std::max(0.0f, p.life / 0.5f));
            dot.setFillColor(c);
            activeTarget->draw(dot);
        }
    }

    void drawHud() {
        sf::RectangleShape bar({static_cast<float>(WIN_W), HUD_H});
        bar.setFillColor(sf::Color(25, 25, 35));
        activeTarget->draw(bar);
        drawText("Score " + std::to_string(score), 24, sf::Color::White, 14, 10);
        drawText("Level " + std::to_string(1 + hits / 10), 16,
                 sf::Color(180, 180, 195), 14, 42);
        if (combo >= 2)
            drawText(std::to_string(combo) + " COMBO", 26,
                     sf::Color(241, 196, 15), WIN_W / 2, 34, true);
        for (int i = 0; i < 3; ++i) {    // lives as hearts (circles)
            sf::CircleShape heart(10);
            heart.setOrigin(10, 10);
            heart.setPosition(WIN_W - 28 - i * 30, 26);
            heart.setFillColor(i < lives ? sf::Color(231, 76, 60)
                                         : sf::Color(90, 90, 100));
            activeTarget->draw(heart);
        }
        if (tones.isMuted())
            drawText("muted (M)", 14, sf::Color(180, 180, 195), WIN_W - 92, 46);

        if (judgementTimer > 0)
            drawText(judgement, 40, judgementColour, WIN_W / 2, HIT_Y - 130, true);
    }

    void drawOverlay(const std::string& title, const std::string& hint) {
        sf::RectangleShape shade({static_cast<float>(WIN_W),
                                  static_cast<float>(WIN_H)});
        shade.setFillColor(sf::Color(0, 0, 0, 160));
        activeTarget->draw(shade);
        drawText(title, 52, sf::Color::White, WIN_W / 2, 320, true);
        drawText(hint, 19, sf::Color(220, 220, 220), WIN_W / 2, 400, true);
    }

    void drawMenu() {
        sf::RectangleShape shade({static_cast<float>(WIN_W),
                                  static_cast<float>(WIN_H)});
        shade.setFillColor(sf::Color(15, 15, 28, 215));
        activeTarget->draw(shade);

        drawText("MAGIC TILES", 54, sf::Color::White, WIN_W / 2, 130, true);
        drawText("DSA Lab Project  -  C++ & SFML", 19,
                 sf::Color(170, 180, 220), WIN_W / 2, 178, true);

        drawText("Player name (type to edit):", 18, sf::Color(200, 200, 210),
                 WIN_W / 2, 250, true);
        sf::RectangleShape box({260, 48});
        box.setOrigin(130, 24);
        box.setPosition(WIN_W / 2, 292);
        box.setFillColor(sf::Color(35, 35, 52));
        box.setOutlineColor(sf::Color(52, 152, 219));
        box.setOutlineThickness(2);
        activeTarget->draw(box);
        drawText(playerName.empty() ? "_" : playerName, 26, sf::Color::White,
                 WIN_W / 2, 292, true);

        int best = 0;
        if (bestScores.get(playerName, best))
            drawText("Your best: " + std::to_string(best), 18,
                     sf::Color(241, 196, 15), WIN_W / 2, 340, true);

        drawText("Press D  F  J  K  (or click a lane)", 21, sf::Color::White,
                 WIN_W / 2, 420, true);
        drawText("when a black tile crosses the blue line.", 18,
                 sf::Color(200, 200, 210), WIN_W / 2, 452, true);
        drawText("U undo    P pause    M mute", 17, sf::Color(170, 170, 185),
                 WIN_W / 2, 492, true);

        sf::RectangleShape button({220, 56});
        button.setOrigin(110, 28);
        button.setPosition(WIN_W / 2, 580);
        button.setFillColor(sf::Color(46, 204, 113));
        activeTarget->draw(button);
        drawText("START  (Enter)", 24, sf::Color::White, WIN_W / 2, 580, true);
    }

    void drawGameOver() {
        sf::RectangleShape shade({static_cast<float>(WIN_W),
                                  static_cast<float>(WIN_H)});
        shade.setFillColor(sf::Color(15, 15, 28, 220));
        activeTarget->draw(shade);

        drawText("GAME OVER", 50, sf::Color(231, 76, 60), WIN_W / 2, 110, true);
        drawText(playerName + "  -  Score " + std::to_string(score), 28,
                 sf::Color::White, WIN_W / 2, 175, true);

        int attempts = hits + misses + wrongPresses;
        int accuracy = attempts ? (100 * hits / attempts) : 0;
        drawText("Max combo " + std::to_string(maxCombo) +
                     "    Accuracy " + std::to_string(accuracy) + "%",
                 19, sf::Color(200, 200, 210), WIN_W / 2, 218, true);

        drawText("LEADERBOARD", 24, sf::Color(241, 196, 15),
                 WIN_W / 2, 290, true);
        int shown = std::min<std::size_t>(leaderboard.size(), 5);
        for (int i = 0; i < shown; ++i) {
            std::string row = std::to_string(i + 1) + ".  " +
                              leaderboard[i].first + "   " +
                              std::to_string(leaderboard[i].second);
            bool isPlayer = leaderboard[i].first == playerName;
            drawText(row, 21, isPlayer ? sf::Color(46, 204, 113)
                                       : sf::Color::White,
                     WIN_W / 2, 335 + i * 36, true);
        }
        drawText("R  play again      Esc  menu", 19,
                 sf::Color(220, 220, 220), WIN_W / 2, 600, true);
    }
};

int main(int argc, char* argv[]) {
    Game game;
    if (argc >= 3 && std::string(argv[1]) == "--playtest")
        return game.runPlaytest(argv[2]);
    game.run();
    return 0;
}
