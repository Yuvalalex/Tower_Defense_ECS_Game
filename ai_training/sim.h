// Grade Defense without graphics: the smallest version of the rules an agent can train on.
// Values come from src/GameConfig.h and the update order from src/Game.cpp. Differences are listed in README.md.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include "GameConfig.h"

namespace gd {
namespace cfg = grade_defense::config;
constexpr int Rows = cfg::Rows, Cols = cfg::Columns, Cells = Rows * Cols, Kinds = 3;
constexpr float Step = 1.f / 30.f;      // The game uses 1/120; test_sim checks that the outcome matches.
constexpr int StepsPerTick = 15;        // Both sides may act once per tick, every half second.
constexpr float TickSeconds = StepsPerTick * Step;
constexpr float LineX = cfg::SubmissionLineX, SpawnX = cfg::SpawnX, CellW = cfg::ColumnWidth;
constexpr float columnX(int c) { return cfg::columnX(c); }

enum Unit { Tutor, NoteTaker, Coffee };
enum Task { Homework, PopQuiz, FinalProject };

constexpr int UnitCost[Kinds]{cfg::UnitSpecs[0].cost, cfg::UnitSpecs[1].cost, cfg::UnitSpecs[2].cost};
constexpr int UnitHealth[Kinds]{cfg::UnitSpecs[0].health, cfg::UnitSpecs[1].health, cfg::UnitSpecs[2].health};
constexpr float PickupDelay = 1.f;      // Study hours reach the bank this long after they appear.

struct TaskSpec { float speed; int health, bite; float biteInterval; int penalty; float width; int cost; };
constexpr TaskSpec taskSpec(int kind, int cost) {
    const auto& t = cfg::AssignmentSpecs[static_cast<std::size_t>(kind)];
    return {t.speed, t.health, t.attack.damage, t.attack.intervalSeconds, t.penalty, t.collider.width, cost};
}
// `cost` is not in the game: what an enemy agent pays from its wave budget (PRD section 9 suggests one).
constexpr TaskSpec Tasks[Kinds]{taskSpec(Homework, 3), taskSpec(PopQuiz, 2), taskSpec(FinalProject, 10)};
constexpr int CheapestTask = 2;

constexpr int StartHours = cfg::StartHours, PassGrade = grade_defense::Average{}.passingGrade;
constexpr int Waves = static_cast<int>(cfg::Semester.back().wave) + 1;
constexpr int WaveBudget[Waves]{3, 6, 10, 15, 21};
constexpr float WaveWindow = 20.f;      // An enemy agent must spend a wave's budget within this time.
constexpr float FirstWaveDelay = 10.f;  // Only against an enemy agent.
constexpr float WaveSpan = 50.f;        // Scales the wave clock that an agent sees.
constexpr float MaxSeconds = 600.f;     // A stalled round ends here and does not count as a win.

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
struct Solution { int row; float x, age; };
struct Spawn { int wave; float time; int kind, row; };
enum class State { Running, Won, Lost, TimedOut };

class Game {
public:
    float now = 0;
    int hours = StartHours, average = 100, wave = 0, waves = Waves;
    float waveStart = 0;
    int budget = WaveBudget[0];
    State state = State::Running;
    float enemyGap = 0, lastSend = -100.f; // Handicap: least time between two sends of an enemy agent.
    bool agentEnemy = false;            // false: `schedule` drives the spawns, true: enemyAct() does.
    std::array<Defender, Cells> grid{};
    std::vector<Assignment> tasks;
    std::vector<Solution> solutions;
    static_assert(cfg::ClockHours == cfg::NoteTakerProducer.hoursPerCycle, "income keeps times only");
    std::vector<float> income;          // Times at which study hours get collected.
    std::vector<Spawn> schedule;
    std::size_t nextSpawn = 0;
    float clockTimer = cfg::BaseClock.remainingSeconds;
    int solved = 0, crossed = 0;

    void reset(std::uint64_t seed, bool enemyIsAgent, float gap = 0) {
        *this = Game{};
        enemyGap = gap;
        agentEnemy = enemyIsAgent;
        if (enemyIsAgent) waveStart = FirstWaveDelay;
        else makeSchedule(seed);
    }

    // The game's own semester in one game of eight. Otherwise its lanes are shuffled within each wave, and in half
    // of those games every lane is random and the times move by up to 3 seconds.
    void makeSchedule(std::uint64_t seed) {
        Rng rng(seed * 7919 + 17);
        const bool exact = rng.below(8) == 0, loose = rng.below(2) == 0;
        int lanes[Waves][Rows];
        for (auto& wave : lanes)
            for (int r = 0; r < Rows; ++r) { const int j = rng.below(r + 1); wave[r] = wave[j]; wave[j] = r; }
        for (const auto& e : cfg::Semester) {
            Spawn s{static_cast<int>(e.wave), e.timeSeconds, static_cast<int>(e.kind), e.row};
            if (!exact) s.row = loose ? rng.below(Rows) : lanes[s.wave][s.row];
            if (!exact && loose) s.time = std::max(0.f, s.time + 6.f * rng.uniform() - 3.f);
            schedule.push_back(s);
        }
        std::sort(schedule.begin(), schedule.end(),
                  [](const Spawn& a, const Spawn& b) { return a.wave != b.wave ? a.wave < b.wave : a.time < b.time; });
    }

    bool canPlace(int kind, int cell) const { return hours >= UnitCost[kind] && grid[cell].kind < 0; }
    void place(int kind, int cell) {
        grid[cell] = {kind, UnitHealth[kind], kind == Tutor ? cfg::TutorShooter.remainingSeconds : cfg::NoteTakerProducer.remainingSeconds, 1.f};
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
        std::erase_if(income, [&](float t) { if (now < t) return false; hours += cfg::ClockHours; return true; });
        if ((clockTimer -= Step) <= 0) { clockTimer += cfg::BaseClock.intervalSeconds; income.push_back(now + PickupDelay); }
        for (auto& d : grid)
            if (d.kind == NoteTaker && (d.timer -= Step) <= 0) { d.timer += cfg::NoteTakerProducer.intervalSeconds; income.push_back(now + PickupDelay); }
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
            const float reach = (cfg::UnitCollider.width + Tasks[a.kind].width) / 2;
            int blocker = -1;                   // The nearest unit it touches and has not passed.
            for (int c = 0; c < Cols; ++c) {
                const float gap = a.x - columnX(c);
                if (grid[a.row * Cols + c].kind >= 0 && gap >= 0 && gap <= reach) blocker = a.row * Cols + c;
            }
            if (blocker >= 0 && blocker != a.blocker) a.biteTimer = Tasks[a.kind].biteInterval * 0.5f;
            a.blocker = blocker;
        }
    }

    void movement() {
        for (auto& a : tasks) if (a.blocker < 0) a.x -= Tasks[a.kind].speed * Step;
        for (auto& s : solutions) s.x += cfg::TutorShooter.projectileSpeed * Step;
    }

    void coffee() {
        constexpr int Radius = cfg::CoffeeMachineAura.radiusInCells;
        for (auto& d : grid) d.boost = 1.f;
        for (int m = 0; m < Cells; ++m) {
            if (grid[m].kind != Coffee) continue;
            const int row = m / Cols, col = m % Cols;
            for (int r = std::max(0, row - Radius); r <= std::min(Rows - 1, row + Radius); ++r)
                for (int c = std::max(0, col - Radius); c <= std::min(Cols - 1, col + Radius); ++c) grid[r * Cols + c].boost = cfg::CoffeeMachineAura.rateMultiplier;
        }
    }

    void shooting() {
        std::array<float, Rows> furthest;
        furthest.fill(-1.f);
        for (const auto& a : tasks) if (a.x <= cfg::ShootingLimitX) furthest[a.row] = std::max(furthest[a.row], a.x);
        for (int i = 0; i < Cells; ++i) {
            auto& d = grid[i];
            if (d.kind != Tutor) continue;
            d.timer = std::max(0.f, d.timer - Step * d.boost);
            const float x = columnX(i % Cols);
            if (d.timer > 0 || furthest[i / Cols] < x) continue;
            solutions.push_back({i / Cols, x + cfg::MuzzleOffsetX, 0.f});
            d.timer = cfg::TutorShooter.intervalSeconds;
        }
    }

    void collisions() {
        std::erase_if(solutions, [&](const Solution& s) {
            Assignment* first = nullptr;
            for (auto& a : tasks) {
                const float reach = (cfg::SolutionCollider.width + Tasks[a.kind].width) / 2;
                if (!a.ended && a.row == s.row && std::abs(a.x - s.x) <= reach && (!first || a.x < first->x)) first = &a;
            }
            if (!first) return false;
            if ((first->health -= cfg::TutorShooter.damage) <= 0) { first->ended = true; ++solved; }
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
        std::erase_if(solutions, [](Solution& s) { return (s.age += Step) >= cfg::SolutionLifetime; });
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
    s[3] = std::clamp((g.now - g.waveStart) / WaveSpan, -1.f, 2.f);
    s[4] = g.agentEnemy ? g.budget / 21.f : 0.f;
    s[5] = g.hours >= UnitCost[NoteTaker]; s[6] = g.hours >= UnitCost[Coffee]; s[7] = g.hours >= UnitCost[Tutor];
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
