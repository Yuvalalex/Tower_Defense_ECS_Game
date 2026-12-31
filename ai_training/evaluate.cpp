// Plays many test games between two named players and prints one CSV line.
//   ./evaluate <defender> <enemy> [games] [sight] [gap]
// defender: random | beginner | heuristic | <net.bin>[@noise][~slow] | help<average>/<seconds>/<calls>:<net.bin>
// enemy: waves | random | <net.bin>[@noise]
// noise is the share of decisions replaced by a random legal one. slow: the net decides only once
// in that many half-second ticks. help85/30/1: a beginner who, once the average is 85 or less, hands the
// board to the net for 30 seconds, at most once a wave and 1 time in all.
#include <omp.h>
#include <chrono>
#include <memory>
#include "net.h"
using namespace gd;

namespace {
struct Player {
    std::string name; bool help = false; float noise = 0, helpAt = 0, helpFor = 0; int calls = 0, slow = 1; std::unique_ptr<Net> net;
    explicit Player(std::string n) : name(n) {
        if (std::sscanf(n.c_str(), "help%f/%f/%d:", &helpAt, &helpFor, &calls) == 3) { help = true; n = n.substr(n.find(':') + 1); }
        if (const auto at = n.find('~'); at != std::string::npos) { slow = std::max(1, std::stoi(n.substr(at + 1))); n = n.substr(0, at); }
        if (const auto at = n.find('@'); at != std::string::npos) { noise = std::stof(n.substr(at + 1)); n = n.substr(0, at); }
        if (n.ends_with(".bin")) net = std::make_unique<Net>(Net::load(n));
    }
};
int ask(const Net& net, const Game& g, int sight, const std::uint8_t* mask, Rng& rng, bool defender) {
    float x[ObsSize], prob[DefActions];
    Net::Pass s;
    observe(g, sight, x);
    if (defender) x[ObsSize - 4] = 0;
    net.forward(x, s);
    softmax(s.logits, mask, net.out, prob);
    return sample(prob, net.out, rng);
}
}

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: evaluate <defender> <enemy> [games] [sight] [gap]\n"); return 2; }
    const Player def(argv[1]), enemy(argv[2]);
    const int games = argc > 3 ? std::stoi(argv[3]) : 4000, sight = argc > 4 ? std::stoi(argv[4]) : -1;
    const float gap = argc > 5 ? std::stof(argv[5]) : 0;
    if (!def.net && def.name != "random" && def.name != "beginner" && def.name != "heuristic") { std::fprintf(stderr, "unknown defender\n"); return 2; }
    if (!enemy.net && enemy.name != "waves" && enemy.name != "random") { std::fprintf(stderr, "unknown enemy\n"); return 2; }
    if ((def.net && def.net->out != DefActions) || (enemy.net && enemy.net->out != EnemyActions)) { std::fprintf(stderr, "network plays the other side\n"); return 2; }
    long wins = 0, timeouts = 0, placed[Kinds]{}, sent[Kinds]{}; double grade = 0, seconds = 0;
    const auto start = std::chrono::steady_clock::now();
#pragma omp parallel for schedule(dynamic, 16) reduction(+ : wins, timeouts, grade, seconds, placed, sent)
    for (int i = 0; i < games; ++i) {
        const std::uint64_t seed = (1ull << 41) + static_cast<std::uint64_t>(i);
        Game g; g.reset(seed, enemy.name != "waves", gap);
        Rng rng(seed ^ 0xABCDEF);
        float helpUntil = -1;
        int calls = 0, lastCall = -1, ticks = 0;
        while (g.state == State::Running) {
            std::uint8_t dm[DefActions], em[EnemyActions];
            defMask(g, dm);
            bool useNet = def.net != nullptr;
            if (def.help) { if (calls < def.calls && g.wave > lastCall && g.average <= def.helpAt) { ++calls; lastCall = g.wave; helpUntil = g.now + def.helpFor; } useNet = g.now < helpUntil; }
            int a;
            if (useNet && ticks++ % def.slow) a = 0;
            else if (useNet) a = def.noise > 0 && rng.uniform() < def.noise ? randomLegal(dm, DefActions, rng) : ask(*def.net, g, sight, dm, rng, true);
            else if (def.help || def.name == "beginner") a = beginnerDefender(g, rng);
            else a = def.name == "random" ? randomDefender(g, rng) : heuristicDefender(g);
            int b = 0;
            if (g.agentEnemy) {
                enemyMask(g, em);
                b = !enemy.net || (enemy.noise > 0 && rng.uniform() < enemy.noise) ? randomLegal(em, EnemyActions, rng) : ask(*enemy.net, g, -1, em, rng, false);
            }
            if (a) ++placed[(a - 1) / Cells];
            if (b) ++sent[(b - 1) / Rows];
            g.defAct(a);
            g.enemyAct(b);
            g.tick();
        }
        wins += g.state == State::Won; timeouts += g.state == State::TimedOut; grade += g.average; seconds += g.now;
    }
    const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    const double p = double(wins) / games, n = games;
    std::printf("%s,%s,%d,sight=%d,gap=%g,win=%.1f%%,+-%.1f,grade=%.1f,timeouts=%ld,round=%.0fs,tutors=%.1f,notes=%.1f,coffee=%.1f,sent=%.1f/%.1f/%.1f,realtime_x%.0f\n",
        argv[1], argv[2], games, sight, gap, 100 * p, 196 * std::sqrt(p * (1 - p) / n), grade / n, timeouts, seconds / n,
        placed[0] / n, placed[1] / n, placed[2] / n, sent[0] / n, sent[1] / n, sent[2] / n, seconds / wall);
}
