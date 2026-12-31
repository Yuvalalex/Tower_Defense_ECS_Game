// Grade Defense without graphics: the smallest version of the rules an agent can train on.
// Values and update order follow partB/mm.cpp and PRD.md. Differences are listed in README.md.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gd {
constexpr int Rows = 5, Cols = 9, Cells = Rows * Cols, Kinds = 3;
constexpr float Step = 1.f / 30.f;      // The mockup uses 1/120; test_sim checks that the outcome matches.
constexpr int StepsPerTick = 15;        // Both sides may act once per tick, every half second.
constexpr float TickSeconds = StepsPerTick * Step;
constexpr float LineX = 150.f, SpawnX = 1172.f, Width = 1200.f, CellW = 110.f;
constexpr float columnX(int c) { return 205.f + CellW * c; }

enum Unit { Tutor, NoteTaker, Coffee };
enum Task { Homework, PopQuiz, FinalProject };

constexpr int UnitCost[Kinds]{100, 50, 75};
constexpr int UnitHealth[Kinds]{6, 4, 9};
constexpr float TutorInterval = 1.6f, SolutionSpeed = 430.f, SolutionLife = 2.4f;
constexpr float NoteInterval = 12.f, ClockInterval = 9.f, CoffeeMultiplier = 1.8f;
constexpr int HoursPerItem = 25;

struct TaskSpec { float speed; int health, bite; float biteInterval; int penalty; float size; int cost; };
// `cost` is new: what the enemy pays from its wave budget (PRD section 9 suggests a budget per wave).
constexpr TaskSpec Tasks[Kinds]{{60, 7, 1, 1.0f, 10, 118, 3}, {115, 3, 1, 0.7f, 8, 100, 2}, {50, 40, 2, 1.1f, 25, 162, 10}};
constexpr int CheapestTask = 2;

constexpr int StartHours = 200, PassGrade = 60;
constexpr int Waves = 5;
constexpr int WaveBudget[Waves]{3, 6, 10, 15, 21};
constexpr float WaveWindow = 20.f;      // The enemy must spend a wave's budget within this time.
constexpr float FirstWaveDelay = 10.f;
constexpr float MaxSeconds = 400.f;     // A stalled round ends here and does not count as a win.

constexpr int DefActions = 1 + Kinds * Cells;   // 0 = wait, else 1 + kind * Cells + row * Cols + column.
constexpr int EnemyActions = 1 + Kinds * Rows;  // 0 = wait, else 1 + kind * Rows + row.
constexpr int Bins = 10;
constexpr int ObsSize = Cells * 4 + Kinds * Rows * Bins + Rows + 8;

struct Rng {
    std::uint64_t s;
    explicit Rng(std::uint64_t seed = 1) : s(seed) {}
    std::uint64_t next() {
        std::uint64_t z = (s += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    float uniform() { return static_cast<float>(next() >> 40) * (1.f / 16777216.f); }
    int below(int n) { return static_cast<int>(next() % static_cast<std::uint64_t>(n)); }
};

struct Defender { int kind = -1, health = 0; float timer = 0, boost = 1; };
struct Assignment { int kind, row; float x; int health; int blocker = -1; float biteTimer = 0; bool ended = false; };
struct Solution { int row; float x, muzzle, age; };
struct Spawn { int wave; float time; int kind, row; };
enum class State { Running, Won, Lost, TimedOut };

class Game {
public:
    float now = 0;
    int hours = StartHours, average = 100, wave = 0, waves = Waves;
    float waveStart = FirstWaveDelay;
    int budget = WaveBudget[0];
    State state = State::Running;
    float enemyGap = 0, lastSend = -100.f; // Handicap: least time between two sends of an enemy agent.
    bool agentEnemy = false;            // false: `schedule` drives the spawns, true: enemyAct() does.
    std::array<Defender, Cells> grid{};
    std::vector<Assignment> tasks;
    std::vector<Solution> solutions;
    std::vector<float> income;          // Times at which study hours get collected.
    std::vector<Spawn> schedule;
    std::size_t nextSpawn = 0;
    float clockTimer = 3.f;
    int solved = 0, crossed = 0;

    void reset(std::uint64_t seed, bool enemyIsAgent, float gap = 0) {
        *this = Game{};
        enemyGap = gap;
        agentEnemy = enemyIsAgent;
        if (!enemyIsAgent) makeSchedule(seed);
    }

    // Random waves that spend exactly the budget a trained enemy gets.
    void makeSchedule(std::uint64_t seed) {
        Rng rng(seed * 7919 + 17);
        for (int w = 0; w < Waves; ++w) {
            const std::size_t first = schedule.size();
            for (int left = WaveBudget[w]; left >= CheapestTask;) {
                const int k = rng.below(Kinds);
                if (Tasks[k].cost > left || (k == FinalProject && w < 2)) continue;
                left -= Tasks[k].cost;
                schedule.push_back({w, rng.uniform() * WaveWindow, k, rng.below(Rows)});
            }
            std::sort(schedule.begin() + static_cast<long>(first), schedule.end(),
                      [](const Spawn& a, const Spawn& b) { return a.time < b.time; });
        }
    }

    bool canPlace(int kind, int cell) const { return hours >= UnitCost[kind] && grid[cell].kind < 0; }
    void place(int kind, int cell) {
        grid[cell] = {kind, UnitHealth[kind], kind == Tutor ? 0.4f : NoteInterval, 1.f};
    }
    void defAct(int action) {
        if (action <= 0) return;
        const int kind = (action - 1) / Cells, cell = (action - 1) % Cells;
        if (!canPlace(kind, cell)) return;
        hours -= UnitCost[kind];
        place(kind, cell);
    }

    bool enemyWindowOpen() const { return now >= waveStart && now < waveStart + WaveWindow; }
    bool canSend(int kind) const { return enemyWindowOpen() && now - lastSend >= enemyGap - 0.01f && budget >= Tasks[kind].cost && !(kind == FinalProject && wave < 2); }
    void enemyAct(int action) {
        if (action <= 0) return;
        const int kind = (action - 1) / Rows;
        if (!canSend(kind)) return;
        budget -= Tasks[kind].cost;
        lastSend = now;
        spawn(kind, (action - 1) % Rows);
    }

    // Half a second of play. Returns the grade points lost in it.
    int tick() {
        const int before = average;
        for (int i = 0; i < StepsPerTick && state == State::Running; ++i) step();
        return before - average;
    }

    void step() {
        now += Step;
        resources(); waveControl(); taskAI(); movement(); coffee(); shooting(); collisions(); attacks(); grades();
        cleanup(); gameState();
    }

private:
    void spawn(int kind, int row) { tasks.push_back({kind, row, SpawnX, Tasks[kind].health}); }

    void resources() {
        std::erase_if(income, [&](float t) { if (now < t) return false; hours += HoursPerItem; return true; });
        if ((clockTimer -= Step) <= 0) { clockTimer += ClockInterval; income.push_back(now + 2.5f); }
        for (auto& d : grid)
            if (d.kind == NoteTaker && (d.timer -= Step) <= 0) { d.timer += NoteInterval; income.push_back(now + 1.6f); }
    }

    bool waveSpawned() const {
        if (agentEnemy) return now >= waveStart + WaveWindow || (now >= waveStart && budget < CheapestTask);
        return nextSpawn >= schedule.size() || schedule[nextSpawn].wave != wave;
    }

    void waveControl() {
        if (!agentEnemy)
            while (nextSpawn < schedule.size() && schedule[nextSpawn].wave == wave && now - waveStart >= schedule[nextSpawn].time) {
                spawn(schedule[nextSpawn].kind, schedule[nextSpawn].row);
                ++nextSpawn;
            }
        if (waveSpawned() && tasks.empty() && wave + 1 < waves) {
            ++wave;
            waveStart = now;
            budget = WaveBudget[wave];
        }
    }

    void taskAI() {
        for (auto& a : tasks) {
            if (a.blocker >= 0) continue;
            const float reach = 34.f + Tasks[a.kind].size * 0.12f;
            for (int c = 0; c < Cols; ++c) {
                const float gap = a.x - columnX(c);
                if (grid[a.row * Cols + c].kind >= 0 && gap >= 0 && gap <= reach) {
                    a.blocker = a.row * Cols + c;
                    a.biteTimer = Tasks[a.kind].biteInterval * 0.5f;
                    break;
                }
            }
        }
    }

    void movement() {
        for (auto& a : tasks) if (a.blocker < 0) a.x -= Tasks[a.kind].speed * Step;
        for (auto& s : solutions) s.x += SolutionSpeed * Step;
    }

    void coffee() {
        for (auto& d : grid) d.boost = 1.f;
        for (int m = 0; m < Cells; ++m) {
            if (grid[m].kind != Coffee) continue;
            const int row = m / Cols, col = m % Cols;
            for (int r = std::max(0, row - 1); r <= std::min(Rows - 1, row + 1); ++r)
                for (int c = std::max(0, col - 1); c <= std::min(Cols - 1, col + 1); ++c) grid[r * Cols + c].boost = CoffeeMultiplier;
        }
    }

    void shooting() {
        std::array<float, Rows> furthest;
        furthest.fill(-1.f);
        for (const auto& a : tasks) if (a.x < Width - 20.f) furthest[a.row] = std::max(furthest[a.row], a.x);
        for (int i = 0; i < Cells; ++i) {
            auto& d = grid[i];
            if (d.kind != Tutor) continue;
            d.timer = std::max(0.f, d.timer - Step * d.boost);
            const float x = columnX(i % Cols);
            if (d.timer > 0 || furthest[i / Cols] <= x) continue;
            solutions.push_back({i / Cols, x + 34.f, x + 34.f, 0.f});
            d.timer = TutorInterval;
        }
    }

    void collisions() {
        std::erase_if(solutions, [&](const Solution& s) {
            Assignment* first = nullptr;
            for (auto& a : tasks) {
                const float half = Tasks[a.kind].size * 0.2f;
                if (!a.ended && a.row == s.row && a.x + half >= s.muzzle && std::abs(a.x - s.x) <= half && (!first || a.x < first->x)) first = &a;
            }
            if (!first) return false;
            if (--first->health <= 0) { first->ended = true; ++solved; }
            return true;
        });
    }

    void attacks() {
        for (auto& a : tasks) {
            if (a.ended || a.blocker < 0 || grid[a.blocker].health <= 0) continue;
            if ((a.biteTimer -= Step) > 0) continue;
            a.biteTimer += Tasks[a.kind].biteInterval;
            grid[a.blocker].health -= Tasks[a.kind].bite;
        }
    }

    void grades() {
        for (auto& a : tasks) {
            if (a.ended || a.x > LineX) continue;
            average -= Tasks[a.kind].penalty;
            a.ended = true;
            ++crossed;
        }
    }

    void cleanup() {
        for (auto& a : tasks) if (a.blocker >= 0 && grid[a.blocker].health <= 0) a.blocker = -1;
        for (auto& d : grid) if (d.kind >= 0 && d.health <= 0) d = {};
        std::erase_if(tasks, [](const Assignment& a) { return a.ended; });
        std::erase_if(solutions, [](Solution& s) { return (s.age += Step) >= SolutionLife; });
    }

    void gameState() {
        if (average < PassGrade) state = State::Lost;
        else if (wave == waves - 1 && waveSpawned() && tasks.empty()) state = State::Won;
        else if (now >= MaxSeconds) state = State::TimedOut;
    }
};

// ---------------------------------------------------------------- what an agent sees and may do

// sight < 0: sees everything. Otherwise an assignment is visible only when one of the player's own
// units stands in the same lane, at most `sight` cells in front of it or behind it.
inline bool visible(const Game& g, const Assignment& a, int sight) {
    if (sight < 0) return true;
    for (int c = 0; c < Cols; ++c)
        if (g.grid[a.row * Cols + c].kind >= 0 && std::abs(a.x - columnX(c)) <= sight * CellW) return true;
    return false;
}

inline void observe(const Game& g, int sight, float* o) {
    std::fill(o, o + ObsSize, 0.f);
    for (int i = 0; i < Cells; ++i)
        if (const auto& d = g.grid[i]; d.kind >= 0) {
            o[i * 4 + d.kind] = 1.f;
            o[i * 4 + 3] = static_cast<float>(d.health) / UnitHealth[d.kind];
        }
    float* bins = o + Cells * 4;
    float* lead = bins + Kinds * Rows * Bins;
    for (const auto& a : g.tasks) {
        if (!visible(g, a, sight)) continue;
        const int b = std::clamp(static_cast<int>((a.x - LineX) / CellW), 0, Bins - 1);
        bins[(a.kind * Rows + a.row) * Bins + b] += static_cast<float>(a.health) / 10.f;
        lead[a.row] = std::max(lead[a.row], 1.f - (a.x - LineX) / (SpawnX - LineX));
    }
    float* s = lead + Rows;
    s[0] = std::min(g.hours / 200.f, 3.f);
    s[1] = (g.average - PassGrade) / 40.f;
    s[2] = static_cast<float>(g.wave) / (Waves - 1);
    s[3] = std::clamp((g.now - g.waveStart) / WaveWindow, -1.f, 2.f);
    s[4] = g.agentEnemy ? g.budget / 21.f : 0.f;
    s[5] = g.hours >= 50; s[6] = g.hours >= 75; s[7] = g.hours >= 100;
}

inline void defMask(const Game& g, std::uint8_t* m) {
    m[0] = 1;
    for (int k = 0; k < Kinds; ++k) for (int c = 0; c < Cells; ++c) m[1 + k * Cells + c] = g.canPlace(k, c);
}
inline void enemyMask(const Game& g, std::uint8_t* m) {
    m[0] = 1;
    for (int k = 0; k < Kinds; ++k) for (int r = 0; r < Rows; ++r) m[1 + k * Rows + r] = g.canSend(k);
}

// ---------------------------------------------------------------- hand-written players, for comparison

inline int randomLegal(const std::uint8_t* m, int n, Rng& rng) {
    int legal = 0, pick = 0;
    for (int i = 0; i < n; ++i) if (m[i] && rng.below(++legal) == 0) pick = i;
    return pick;
}
inline int randomDefender(const Game& g, Rng& rng) {
    std::uint8_t m[DefActions];
    defMask(g, m);
    return randomLegal(m, DefActions, rng);
}
inline int randomEnemy(const Game& g, Rng& rng) {
    std::uint8_t m[EnemyActions];
    enemyMask(g, m);
    return randomLegal(m, EnemyActions, rng);
}

// A sensible rule-based player: covers the lane whose visible work outweighs its tutors, builds an
// economy when nothing is urgent, then adds coffee machines next to tutors.
inline int heuristicDefender(const Game& g) {
    std::array<int, Rows> tutors{}, work{};
    int notes = 0, coffees = 0;
    for (int i = 0; i < Cells; ++i) {
        tutors[i / Cols] += g.grid[i].kind == Tutor;
        notes += g.grid[i].kind == NoteTaker;
        coffees += g.grid[i].kind == Coffee;
    }
    for (const auto& a : g.tasks) work[a.row] += a.health;
    const auto put = [&](int kind, int row, int from, int to) {
        for (int c = from; c <= to; ++c) if (g.canPlace(kind, row * Cols + c)) return 1 + kind * Cells + row * Cols + c;
        return 0;
    };
    int worst = 0; float need = -1e9f;
    for (int r = 0; r < Rows; ++r) {
        const float n = work[r] - 8.f * tutors[r];
        if (n > need) { need = n; worst = r; }
    }
    if (need > 0) return put(Tutor, worst, 1, 5);
    if (notes < 5) {
        for (int r = 0; r < Rows; ++r) if (g.grid[r * Cols].kind < 0) return put(NoteTaker, r, 0, 0);
    }
    const int least = static_cast<int>(std::min_element(tutors.begin(), tutors.end()) - tutors.begin());
    if (tutors[least] >= 2 && coffees < 2) return put(Coffee, coffees ? 3 : 1, 3, 3);
    return put(Tutor, least, 1, 5);
}

// A beginner: thinks once in four seconds on average, and half of the time clicks anywhere.
inline int beginnerDefender(const Game& g, Rng& rng) {
    if (rng.below(8)) return 0;
    return rng.below(2) ? randomDefender(g, rng) : heuristicDefender(g);
}
} // namespace gd
