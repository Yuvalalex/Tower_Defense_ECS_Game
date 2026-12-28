// Checks the simulator's rules, its agreement with the mockup, and the network's gradients.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include "net.h"
using namespace gd;

// The scripted round of partB/mm.cpp. Its self test ends in a loss with average 57, 5 solved and 3 late.
static Game mockupRound() {
    Game g;
    g.hours = 50; g.waveStart = 0; g.waves = 2;
    constexpr int start[][3]{{1, 0, 0}, {0, 0, 2}, {1, 1, 0}, {0, 1, 2}, {0, 2, 1}, {1, 3, 0}, {1, 4, 1}, {0, 4, 2}};
    float note = 1.f;
    for (const auto& [k, r, c] : start) {
        g.place(k, r * Cols + c);
        if (k == NoteTaker) { g.grid[r * Cols + c].timer = note; note += 1.1f; }
    }
    g.schedule = {{0, 0.3f, 0, 0}, {0, 1.6f, 1, 3}, {0, 2.6f, 0, 4}, {0, 4.0f, 1, 1},
                  {1, 0.2f, 2, 2}, {1, 1.0f, 0, 3}, {1, 2.5f, 1, 4}, {1, 3.5f, 0, 0}};
    struct Click { float t; int kind, row, col; };
    constexpr Click clicks[]{{1.4f, 2, 1, 1}, {6.6f, 2, 1, 1}, {15.f, 0, 2, 3}, {18.f, 1, 3, 0}, {21.f, -1, 4, 1}};
    std::size_t next = 0;
    while (g.state == State::Running) {
        for (; next < 5 && g.now >= clicks[next].t; ++next) {
            const auto& c = clicks[next];
            if (c.kind < 0) g.grid[c.row * Cols + c.col].health = 0;
            else g.defAct(1 + c.kind * Cells + c.row * Cols + c.col);
        }
        g.step();
        assert(g.hours >= 0);
    }
    return g;
}

int main() {
    const Game mock = mockupRound();
    std::printf("mockup round here: ends at %.2fs, average %d, solved %d, late %d\n", mock.now, mock.average, mock.solved, mock.crossed);
    assert(mock.state == State::Lost && mock.average == 57 && mock.crossed == 3);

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
    for (int w = 0; w < Waves; ++w) {          // Scripted waves spend the enemy's budget and no more.
        Game g; g.reset(77, false);
        int spent = 0;
        for (const auto& s : g.schedule) if (s.wave == w) spent += Tasks[s.kind].cost;
        assert(spent <= WaveBudget[w] && spent > WaveBudget[w] - CheapestTask);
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
