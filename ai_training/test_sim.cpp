// Checks the simulator's rules, its agreement with the game, and the network's gradients.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include "net.h"
#include "Game.h"
#include "Lecturer.h"
using namespace gd;

// Plays one round in the simulator, repeats the same decisions in the game itself, and compares the two.
struct Outcome { float seconds; int average, solved, late; bool won; };
template <class Player>
static bool sameRound(const char* name, Player player) {
    namespace real = grade_defense;
    Game g; g.reset(0, false);
    g.schedule.clear();
    for (const auto& e : cfg::Semester) g.schedule.push_back({static_cast<int>(e.wave), e.timeSeconds, static_cast<int>(e.kind), e.row});
    std::vector<int> actions;
    while (g.state == State::Running) { actions.push_back(player(g)); g.defAct(actions.back()); g.tick(); }
    const Outcome sim{g.now, g.average, g.solved, g.crossed, g.state == State::Won};

    real::startGame();
    Outcome game{};
    int denied = 0;
    for (std::size_t update = 0; real::viewGame().state == real::RoundState::Running; ++update) {
        real::queuePickups();
        if (update % 60 == 0 && update / 60 < actions.size()) real::queueAction(actions[update / 60]);
        real::updateGame();
        game.seconds += cfg::FixedStep;
        for (const auto& e : real::gameEvents()) {
            game.solved += e.type == real::GameEventType::Solved;
            game.late += e.type == real::GameEventType::Submitted;
            denied += e.type == real::GameEventType::Denied;
        }
    }
    game.average = real::viewGame().average;
    game.won = real::viewGame().state == real::RoundState::Won;
    const bool same = sim.won == game.won && sim.average == game.average && std::abs(sim.seconds - game.seconds) < 3.f;
    std::printf("%-12s sim: %s %.1fs average %d solved %d late %d | game: %s %.1fs average %d solved %d late %d, %d denied%s\n", name,
                sim.won ? "won" : "lost", sim.seconds, sim.average, sim.solved, sim.late,
                game.won ? "won" : "lost", game.seconds, game.average, game.solved, game.late, denied, same ? "" : "  <- differs");
    return same;
}

int main() {
    assert(sameRound("idle", [](const Game&) { return 0; }));
    sameRound("heuristic", heuristicDefender);
    int same = 0;
    for (int seed = 0; seed < 40; ++seed) {
        Rng clicks(seed);
        same += sameRound(("beginner " + std::to_string(seed)).c_str(), [&](const Game& g) { return beginnerDefender(g, clicks); });
    }
    std::printf("%d of 40 beginner rounds end the same way in the simulator and in the game\n", same);
    assert(same >= 30);                        // One click denied half a second apart can change the rest of a round.

    Rng rng(5);
    for (int i = 0; i < 300; ++i) {            // Random play from both sides never breaks a rule.
        Game g; g.reset(i, i % 2);
        while (g.state == State::Running) {
            g.defAct(rng.below(4) ? 0 : randomDefender(g, rng));
            g.enemyAct(rng.below(4) ? 0 : randomEnemy(g, rng));
            assert(g.hours >= 0 && g.budget >= 0);
            const int lost = g.tick();
            assert(lost >= 0);
        }
        assert((g.state == State::Lost) == (g.average < PassGrade));
        assert(g.state != State::Won || g.tasks.empty());
    }
    for (int seed = 0; seed < 50; ++seed) {    // Every schedule keeps the semester's assignments, wave by wave.
        Game g; g.reset(seed, false);
        int count[Waves][Kinds]{};
        for (const auto& e : cfg::Semester) ++count[e.wave][static_cast<int>(e.kind)];
        for (const auto& e : g.schedule) { --count[e.wave][e.kind]; assert(e.row >= 0 && e.row < Rows && e.time >= 0); }
        for (const auto& wave : count) for (int left : wave) assert(left == 0);
    }
    {                                          // Limited sight hides an assignment until a unit is close enough.
        Game g; g.place(Tutor, 2 * Cols + 1);
        Assignment a{Homework, 2, columnX(5), 7};
        assert(visible(g, a, -1) && !visible(g, a, 3));
        a.x = columnX(4); assert(visible(g, a, 3));
        a.row = 1; assert(!visible(g, a, 3));
    }
    // Analytic gradients against finite differences, on a loss that touches every output.
    Net n(ObsSize, DefActions, 3);
    float x[ObsSize]; for (auto& v : x) v = rng.below(3) ? 0.f : rng.uniform();
    float dl[DefActions]; for (auto& v : dl) v = rng.uniform() - 0.5f;
    const auto loss = [&] { Net::Pass s; n.forward(x, s); double l = 0.7 * s.value; for (int k = 0; k < DefActions; ++k) l += double(dl[k]) * s.logits[k]; return l; };
    Net::Pass s; n.forward(x, s);
    std::vector<float> g(n.p.size()); n.backward(x, s, dl, 0.7f, g.data());
    double diff = 0, total = 0;
    for (int i = 0; i < 400; ++i) {
        const int j = rng.below(n.size()); const float keep = n.p[j];
        n.p[j] = keep + 1e-2f; const double up = loss(); n.p[j] = keep - 1e-2f; const double down = loss(); n.p[j] = keep;
        diff += std::abs((up - down) / 2e-2 - g[j]); total += std::abs(g[j]);
    }
    std::printf("gradient error %.2f%%\n", 100 * diff / total);
    assert(diff / total < 0.03);
    std::puts("all checks passed");
}
