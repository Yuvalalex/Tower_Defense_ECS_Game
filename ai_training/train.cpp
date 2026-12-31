// PPO training. The agent plays either side, on random waves or against a fixed opponent.
//   ./train --role defender --sight -1 --out runs/def            (sight: -1 = everything, else cells)
//   ./train --role enemy --gap 2 --out runs/enemy      (gap: least seconds between two sends)
// --opponent <net.bin> plays half of the games against that network, the rest against the default opponent
#include <omp.h>
#include <chrono>
#include <cstring>
#include <memory>
#include "net.h"
using namespace gd;

namespace {
struct Options { bool enemy = false; int sight = -1; float gap = 0; long steps = 20'000'000; std::uint64_t seed = 1; std::string out = "runs/x", opponent; };
constexpr int Envs = 256, Horizon = 128, Batch = Envs * Horizon, Mini = 2048, Epochs = 3;
constexpr float Gamma = 0.997f, Lambda = 0.95f, Clip = 0.2f, ValueWeight = 0.5f, Lr = 5e-4f;

struct Env { Game game; Rng rng; bool useNet = false; float ret = 0; };
struct Stat { long games = 0, wins = 0; double grade = 0; };
}

int main(int argc, char** argv) {
    Options o;
    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string k = argv[i], v = argv[i + 1];
        if (k == "--role") o.enemy = v == "enemy";
        else if (k == "--sight") o.sight = std::stoi(v);
        else if (k == "--gap") o.gap = std::stof(v);
        else if (k == "--steps") o.steps = std::stol(v);
        else if (k == "--seed") o.seed = std::stoull(v);
        else if (k == "--out") o.out = v;
        else if (k == "--opponent") o.opponent = v;
        else { std::fprintf(stderr, "unknown option %s\n", k.c_str()); return 2; }
    }
    if (o.opponent.empty()) o.opponent = o.enemy ? "heuristic" : "waves";
    const int A = o.enemy ? EnemyActions : DefActions;
    Net net(ObsSize, A, o.seed);
    std::unique_ptr<Net> rival;                 // See restart() below.
    if (o.opponent != (o.enemy ? "heuristic" : "waves")) rival = std::make_unique<Net>(Net::load(o.opponent));
    if (rival && rival->out != (o.enemy ? DefActions : EnemyActions)) { std::fprintf(stderr, "the opponent plays the same side\n"); return 2; }

    std::vector<Env> envs(Envs);
    // Training seeds stay below 2^40; evaluate.cpp uses seeds above it, so test games are never trained on.
    const auto restart = [&](Env& e) {
        e.useNet = rival && e.rng.below(2);     // With a network as opponent, half of the games are against it.
        do {
            e.game.reset(e.rng.next() >> 24, o.enemy || e.useNet, o.gap);
            // Half of the player's games start from a board that a beginner has played on for up to 200 seconds,
            // because in the game the agent takes over in the middle of somebody else's round.
            if (o.enemy || e.useNet || e.rng.below(2)) break;
            for (int left = e.rng.below(400); left > 0 && e.game.state == State::Running; --left) {
                e.game.defAct(beginnerDefender(e.game, e.rng));
                e.game.tick();
            }
        } while (e.game.state != State::Running);
    };
    for (int i = 0; i < Envs; ++i) { envs[i].rng = Rng(o.seed * 1'000'003 + i); restart(envs[i]); }

    std::vector<float> obs(static_cast<std::size_t>(Batch) * ObsSize), logp(Batch), val(Batch), rew(Batch), adv(Batch), target(Batch);
    std::vector<std::uint8_t> mask(static_cast<std::size_t>(Batch) * A), done(Batch);
    std::vector<int> act(Batch), order(Batch);
    std::vector<float> m(net.p.size()), v(net.p.size());
    const int threads = omp_get_max_threads();
    std::vector<std::vector<float>> grads(threads, std::vector<float>(net.p.size()));
    Rng shuffle(o.seed + 99);
    long adamStep = 0, steps = 0;
    const long updates = o.steps / Batch;
    std::vector<long> snaps;
    for (double f : {0.0, 0.02, 0.05, 0.1, 0.2, 0.4, 1.0}) snaps.push_back(static_cast<long>(f * updates));
    FILE* log = std::fopen((o.out + ".csv").c_str(), "w");
    if (!log) { std::perror(o.out.c_str()); return 1; }
    std::fprintf(log, "steps,seconds,games,defender_win_rate,mean_grade,entropy\n");
    const auto start = std::chrono::steady_clock::now();

    for (long u = 0; u <= updates; ++u) {
        for (std::size_t i = 0; i < snaps.size(); ++i) if (snaps[i] == u) net.save(o.out + "_" + std::to_string(i) + ".bin");
        if (u == updates) break;
        Stat stat;
        long games = 0, wins = 0; double grade = 0;
#pragma omp parallel for schedule(dynamic, 4) reduction(+ : games, wins, grade)
        for (int e = 0; e < Envs; ++e) {
            Env& env = envs[e];
            Net::Pass s;
            float prob[DefActions];
            for (int t = 0; t < Horizon; ++t) {
                const int k = e * Horizon + t;
                float* x = &obs[static_cast<std::size_t>(k) * ObsSize];
                std::uint8_t* mk = &mask[static_cast<std::size_t>(k) * A];
                observe(env.game, o.sight, x);
                if (!o.enemy) x[ObsSize - 4] = 0;       // The player does not see the enemy's budget.
                o.enemy ? enemyMask(env.game, mk) : defMask(env.game, mk);
                net.forward(x, s);
                softmax(s.logits, mk, A, prob);
                const int a = sample(prob, A, env.rng);
                act[k] = a; logp[k] = std::log(prob[a]); val[k] = s.value;
                if (o.enemy) {
                    int d;
                    if (env.useNet) {
                        std::uint8_t dm[DefActions]; Net::Pass ds; float dp[DefActions], dx[ObsSize];
                        observe(env.game, -1, dx); dx[ObsSize - 4] = 0; // The rival was trained without the enemy's budget.
                        defMask(env.game, dm); rival->forward(dx, ds); softmax(ds.logits, dm, DefActions, dp);
                        d = sample(dp, DefActions, env.rng);
                    } else d = heuristicDefender(env.game);
                    env.game.defAct(d);
                    env.game.enemyAct(a);
                } else {
                    int b = 0;
                    if (env.useNet) {
                        std::uint8_t em[EnemyActions]; Net::Pass es; float ep[EnemyActions], ex[ObsSize];
                        observe(env.game, -1, ex);
                        enemyMask(env.game, em); rival->forward(ex, es); softmax(es.logits, em, EnemyActions, ep);
                        b = sample(ep, EnemyActions, env.rng);
                    }
                    env.game.defAct(a);
                    env.game.enemyAct(b);
                }
                float r = -env.game.tick() / 40.f;
                const State st = env.game.state;
                r += st == State::Won ? 1.f : st == State::Lost ? -1.f : 0.f;
                rew[k] = o.enemy ? -r : r;
                done[k] = st != State::Running;
                if (done[k]) { ++games; wins += st == State::Won; grade += env.game.average; restart(env); }
            }
            float last = 0, g = 0;
            { float x[ObsSize]; observe(env.game, o.sight, x); if (!o.enemy) x[ObsSize - 4] = 0; net.forward(x, s); last = s.value; }
            for (int t = Horizon - 1; t >= 0; --t) {
                const int k = e * Horizon + t;
                const float next = done[k] ? 0.f : last;
                g = rew[k] + Gamma * next - val[k] + (done[k] ? 0.f : Gamma * Lambda * g);
                adv[k] = g; target[k] = g + val[k]; last = val[k];
            }
        }
        steps += Batch;

        const float progress = static_cast<float>(u) / updates;
        const float lr = Lr * (1.f - 0.9f * progress), entropyWeight = 0.01f * (1.f - 0.9f * progress);
        double entropySum = 0;
        for (int i = 0; i < Batch; ++i) order[i] = i;
        for (int ep = 0; ep < Epochs; ++ep) {
            for (int i = Batch - 1; i > 0; --i) std::swap(order[i], order[shuffle.below(i + 1)]);
            for (int b = 0; b < Batch; b += Mini) {
                double mean = 0, sq = 0;
                for (int i = b; i < b + Mini; ++i) { mean += adv[order[i]]; sq += static_cast<double>(adv[order[i]]) * adv[order[i]]; }
                mean /= Mini;
                const float sd = static_cast<float>(std::sqrt(std::max(1e-8, sq / Mini - mean * mean)));
                double ent = 0;
#pragma omp parallel reduction(+ : ent)
                {
                    auto& g = grads[omp_get_thread_num()];
                    std::fill(g.begin(), g.end(), 0.f);
                    Net::Pass s; float prob[DefActions], dl[DefActions];
#pragma omp for schedule(static)
                    for (int i = b; i < b + Mini; ++i) {
                        const int k = order[i];
                        const float* x = &obs[static_cast<std::size_t>(k) * ObsSize];
                        const std::uint8_t* mk = &mask[static_cast<std::size_t>(k) * A];
                        net.forward(x, s);
                        softmax(s.logits, mk, A, prob);
                        const float ad = (adv[k] - static_cast<float>(mean)) / sd;
                        const float ratio = std::exp(std::log(std::max(prob[act[k]], 1e-12f)) - logp[k]);
                        const bool clipped = (ad > 0 && ratio > 1 + Clip) || (ad < 0 && ratio < 1 - Clip);
                        const float pg = clipped ? 0.f : -ad * ratio; // d(loss)/d(log prob of the action taken)
                        float H = 0;
                        for (int a = 0; a < A; ++a) if (prob[a] > 0) H -= prob[a] * std::log(prob[a]);
                        for (int a = 0; a < A; ++a) dl[a] = prob[a] > 0 ? (-pg * prob[a] + entropyWeight * prob[a] * (std::log(prob[a]) + H)) / Mini : 0.f;
                        dl[act[k]] += pg / Mini;
                        ent += H;
                        net.backward(x, s, dl, ValueWeight * (s.value - target[k]) * 2.f / Mini, g.data());
                    }
                }
                entropySum += ent;
                auto& g = grads[0];
                double norm = 0;
                for (std::size_t j = 0; j < g.size(); ++j) { for (int t = 1; t < threads; ++t) g[j] += grads[t][j]; norm += static_cast<double>(g[j]) * g[j]; }
                const float scale = std::min(1.f, 0.5f / static_cast<float>(std::sqrt(norm) + 1e-8));
                ++adamStep;
                const float c1 = 1 - std::pow(0.9f, static_cast<float>(adamStep)), c2 = 1 - std::pow(0.999f, static_cast<float>(adamStep));
                for (std::size_t j = 0; j < g.size(); ++j) {
                    const float gj = g[j] * scale;
                    m[j] = 0.9f * m[j] + 0.1f * gj;
                    v[j] = 0.999f * v[j] + 0.001f * gj * gj;
                    net.p[j] -= lr * (m[j] / c1) / (std::sqrt(v[j] / c2) + 1e-5f);
                }
            }
        }
        stat.games = games; stat.wins = wins; stat.grade = grade;
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (games) std::fprintf(log, "%ld,%.1f,%ld,%.4f,%.2f,%.3f\n", steps, secs, games, double(wins) / games, grade / games, entropySum / (Batch * Epochs));
        if (u % 40 == 0 || u == updates - 1) {
            std::fflush(log);
            std::printf("%9ld steps %6.0fs  games %4ld  defender wins %5.1f%%  grade %5.1f  entropy %.2f\n", steps, secs, games, games ? 100.0 * wins / games : 0, games ? grade / games : 0, entropySum / (Batch * Epochs));
            std::fflush(stdout);
        }
    }
    std::fclose(log);
}
